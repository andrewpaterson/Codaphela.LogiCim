/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela KicadImporterLib

Codaphela KicadImporterLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela KicadImporterLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela KicadImporterLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include <stdio.h>
#include "BaseLib/MapStringInt.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/StringHelper.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemSupplyCheck.h"


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin is a chip's ground: "GND", "VSS"...
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemGroundPin(SKicadSchemDesignPin* psPin)
{
	return (psPin->ePart == KSP_Chip) && (psPin->pcPin->GetType() != KSPT_NoConnect) && IsKicadSchemGroundName(psPin->pcPin->GetName());
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin takes a supply into a chip: "VCC", "VCC(A)", "VDD", "3V",
// "V+", or a regulator's "15VIn".
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemSupplyPin(SKicadSchemDesignPin* psPin)
{
	const char*	szName;

	szName = psPin->pcPin->GetName();
	if ((psPin->ePart != KSP_Chip) || (psPin->pcPin->GetType() == KSPT_NoConnect) || IsKicadSchemGroundPin(psPin))
	{
		return false;
	}
	return (psPin->pcPin->GetType() == KSPT_PowerIn) || (strncmp(szName, "VCC", 3) == 0) || (strncmp(szName, "VDD", 3) == 0) || (StringCompare(szName, "V+") == 0) || (StringCompare(szName, "VS") == 0) ||
		IsKicadSchemVoltageLabel(szName) || (HasKicadSchemVoltage(szName) && IsKicadSchemRegulatorPinName(szName, "In"));
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin gives a supply: a regulator's "3.3VOut" or a charge
// pump's "VOUT".  An "OUT" alone is a signal's.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemSupplyOutput(SKicadSchemDesignPin* psPin)
{
	const char*	szName;

	szName = psPin->pcPin->GetName();
	return (psPin->ePart == KSP_Chip) && (psPin->pcPin->GetType() != KSPT_NoConnect) &&
		((psPin->pcPin->GetType() == KSPT_PowerOut) || ((StringInsensitiveCompare(szName, "Out") != 0) && IsKicadSchemRegulatorPinName(szName, "Out")));
}


//////////////////////////////////////////////////////////////////////////
//
// Every check of the wiring, each fault it finds added to pcFaults.
//
//////////////////////////////////////////////////////////////////////////
void CheckKicadSchemDesign(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults)
{
	CKicadSchemSupplyCheck	cSupplies;

	pcFaults->StartDesign(pcDesign);
	cSupplies.Init(pcDesign, pcFaults);
	cSupplies.Check();
	cSupplies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Checks each schematic, by its full path, that none of the others draws, and
// with it all that it draws: a board alone would lack what it's given where
// it's used.  The faults are sorted.  False if one couldn't be read, its path
// added to paszNotRead; the others are checked.
//
//////////////////////////////////////////////////////////////////////////
bool CheckKicadSchematics(CArrayChars* paszSchematics, CKicadSchemReads* pcReads, CKicadSchemFaults* pcFaults, CArrayChars* paszNotRead)
{
	CArrayTemplatePtr<CKicadSchemDesign>	apcDesigns;
	CKicadSchemDesign*						pcDesign;
	CMapStringInt							mcDrawn;
	size									i;
	size									j;

	apcDesigns.Init();
	mcDrawn.Init();
	for (i = 0; i < paszSchematics->NumElements(); i++)
	{
		pcDesign = NewMalloc<CKicadSchemDesign>();
		pcDesign->Init(pcReads);
		apcDesigns.Add(pcDesign);
		if (!pcDesign->Build(paszSchematics->GetText(i)))
		{
			paszNotRead->Add(paszSchematics->GetText(i));
		}
		for (j = 1; j < pcDesign->NumPlaces(); j++)
		{
			mcDrawn.Put(pcDesign->GetPlace(j)->GetSchematic(), 1);
		}
	}
	for (i = 0; i < apcDesigns.NumElements(); i++)
	{
		pcDesign = apcDesigns.GetPtr(i);
		if ((pcDesign->NumPlaces() > 0) && !mcDrawn.HasKey(pcDesign->GetSchematic()))
		{
			CheckKicadSchemDesign(pcDesign, pcFaults);
		}
		pcDesign->Kill();
		free(pcDesign);
	}
	mcDrawn.Kill();
	apcDesigns.Kill();
	pcFaults->Sort();
	return paszNotRead->NumElements() == 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcFaults = pcFaults;
	masSupplies.Init();
	mcRails.Init();
	mabSupplied.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::Kill(void)
{
	mabSupplied.Kill();
	mcRails.Kill();
	masSupplies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::Check(void)
{
	size	i;

	FindSupplies();
	JoinRails();
	CheckRails();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		CheckNet(i);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What each net's names say, and what supplies it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::FindSupplies(void)
{
	size	i;

	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		memset(masSupplies.Add(), 0, sizeof(SKicadSchemNetSupply));
		FindNames(i);
		FindSources(i);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What supply the net is by the names it has at its places: a ground, or a
// voltage where a name says one.  VCC says none.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::FindNames(size uiNet)
{
	SKicadSchemNetSupply*	psSupply;
	SKicadSchemDesignNet*	psNet;
	const char*				szName;
	float32					fVoltage;
	size					i;

	psSupply = masSupplies.Get(uiNet);
	psNet = mpcDesign->GetNet(uiNet);
	for (i = 0; i < psNet->apcNets.NumElements(); i++)
	{
		szName = psNet->apcNets.GetPtr(i)->GetName();
		if (IsKicadSchemGroundName(szName))
		{
			psSupply->bGround |= IsKicadSchemGroundLabel(szName) || (StringCompare(szName, "GNDA") == 0) || (StringCompare(szName, "GNDD") == 0);
		}
		else if (IsKicadSchemVoltageLabel(szName))
		{
			fVoltage = GetKicadSchemSupplyLabelVoltage(szName);
			if (psSupply->bVoltage && (fVoltage != psSupply->fVoltage))
			{
				psSupply->bTwoVoltages = true;
				psSupply->fOther = fVoltage;
			}
			else
			{
				psSupply->bVoltage = true;
				psSupply->fVoltage = fVoltage;
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::FindSources(size uiNet)
{
	SKicadSchemNetSupply*	psSupply;
	SKicadSchemDesignPin*	psPin;
	SKicadSchemDesignPin*	psOther;
	size					i;
	size					j;
	bool					bAnother;

	psSupply = masSupplies.Get(uiNet);
	for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
	{
		psPin = mpcDesign->GetNetPin(uiNet, i);
		if (IsKicadSchemSupplyOutput(psPin))
		{
			//A regulator's tab is another of its output's pins.
			bAnother = false;
			for (j = 0; j < i; j++)
			{
				psOther = mpcDesign->GetNetPin(uiNet, j);
				bAnother |= (psOther->pcSymbol == psPin->pcSymbol) && (psOther->uiPlace == psPin->uiPlace) && IsKicadSchemSupplyOutput(psOther);
			}
			psSupply->uiSources += bAnother ? 0 : 1;
			psSupply->bSupplied = true;
		}
		psSupply->bSupplied |= (psPin->ePart == KSP_Outside) || (psPin->ePart == KSP_Transistor);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Pins of one symbol at one place together.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemPinSymbols(const void* pvPin1, const void* pvPin2)
{
	SKicadSchemDesignPin*	psPin1;
	SKicadSchemDesignPin*	psPin2;

	psPin1 = (SKicadSchemDesignPin*)pvPin1;
	psPin2 = (SKicadSchemDesignPin*)pvPin2;
	if (psPin1->uiPlace != psPin2->uiPlace)
	{
		return (psPin1->uiPlace < psPin2->uiPlace) ? -1 : 1;
	}
	return StringCompare(psPin1->pcSymbol->GetReference(), psPin2->pcSymbol->GetReference());
}


//////////////////////////////////////////////////////////////////////////
//
// Pins of one rail together, and of those the pins at one place, by the
// chip's reference and the pin.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemRailPins(const void* pvPin1, const void* pvPin2)
{
	SKicadSchemDesignPin*	psPin1;
	SKicadSchemDesignPin*	psPin2;
	int						iResult;

	psPin1 = (SKicadSchemDesignPin*)pvPin1;
	psPin2 = (SKicadSchemDesignPin*)pvPin2;
	if (psPin1->uiNet != psPin2->uiNet)
	{
		return (psPin1->uiNet < psPin2->uiNet) ? -1 : 1;
	}
	iResult = CompareKicadSchemPinSymbols(pvPin1, pvPin2);
	return (iResult != 0) ? iResult : StringCompare(psPin1->pcPin->GetNumber(), psPin2->pcPin->GetNumber());
}


//////////////////////////////////////////////////////////////////////////
//
// Makes one rail of the nets that beads, inductors, fuses, diodes and
// switches join: a power switch is taken as on.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::JoinRails(void)
{
	CArrayTemplate<SKicadSchemDesignPin>	asSeries;
	SKicadSchemDesignPin*					psPin;
	size									uiNet;
	size									i;

	mcRails.AddNum(mpcDesign->NumNets());
	asSeries.Init();
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
		{
			psPin = mpcDesign->GetNetPin(uiNet, i);
			if ((psPin->ePart == KSP_Series) || (psPin->ePart == KSP_Diode) || (psPin->ePart == KSP_Switch))
			{
				asSeries.Add(psPin);
			}
		}
	}
	asSeries.QuickSort(CompareKicadSchemPinSymbols);
	for (i = 1; i < asSeries.NumElements(); i++)
	{
		if (CompareKicadSchemPinSymbols(asSeries.Get(i - 1), asSeries.Get(i)) == 0)
		{
			mcRails.Join(asSeries.Get(i - 1)->uiNet, asSeries.Get(i)->uiNet);
		}
	}
	asSeries.Kill();

	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		*mabSupplied.Add() = false;
	}
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		*mabSupplied.Get(mcRails.Find(uiNet)) |= masSupplies.Get(uiNet)->bSupplied;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A rail nothing supplies is a fault of each schematic with a chip on it, at
// the first of its chips' pins there, which says how many more there are.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::CheckRails(void)
{
	CArrayTemplate<SKicadSchemDesignPin>	asPins;
	SKicadSchemDesignPin*					psPin;
	SKicadSchemDesignPin*					psFirst;
	CChars									szText;
	size									uiNet;
	size									uiMore;
	size									i;

	asPins.Init();
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		for (i = 0; (i < mpcDesign->GetNet(uiNet)->uiNumPins) && !*mabSupplied.Get(mcRails.Find(uiNet)); i++)
		{
			psPin = mpcDesign->GetNetPin(uiNet, i);
			if (IsKicadSchemSupplyPin(psPin) || IsKicadSchemGroundPin(psPin))
			{
				asPins.Add(psPin);
				asPins.Tail()->uiNet = mcRails.Find(uiNet);
			}
		}
	}
	asPins.QuickSort(CompareKicadSchemRailPins);
	for (i = 0; i < asPins.NumElements(); i += uiMore + 1)
	{
		psFirst = asPins.Get(i);
		for (uiMore = 0; i + uiMore + 1 < asPins.NumElements(); uiMore++)
		{
			psPin = asPins.Get(i + uiMore + 1);
			if ((psPin->uiNet != psFirst->uiNet) || (psPin->uiPlace != psFirst->uiPlace))
			{
				break;
			}
		}
		szText.Init("nothing supplies its ");
		szText.Append(psFirst->pcPin->GetName());
		if (uiMore > 0)
		{
			szText.Append(", nor ");
			szText.Append(uiMore);
			szText.Append(" more pins on the same rail");
		}
		mpcFaults->Add(KSF_NoSupply, mpcDesign, psFirst, szText.Text());
		szText.Kill();
	}
	asPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A supply pin on a ground or a ground pin on a supply, and what's joined
// that shouldn't be: supplies of two voltages, a supply and a ground, or two
// regulators' outputs.  Each is at the first chip's pin on the net, as a
// net with no chip on it harms nothing.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::CheckNet(size uiNet)
{
	SKicadSchemNetSupply*	psSupply;
	SKicadSchemDesignPin*	psPin;
	SKicadSchemDesignPin*	psChip;
	char					szVoltages[80];
	size					i;

	psSupply = masSupplies.Get(uiNet);
	psChip = NULL;
	for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
	{
		psPin = mpcDesign->GetNetPin(uiNet, i);
		psChip = ((psChip == NULL) && (psPin->ePart == KSP_Chip)) ? psPin : psChip;
		if (IsKicadSchemSupplyPin(psPin) && psSupply->bGround)
		{
			AddFault(KSF_WrongSupply, psPin, "its ", psPin->pcPin->GetName(), " is on a ground");
		}
		else if (IsKicadSchemGroundPin(psPin) && psSupply->bVoltage && (psSupply->fVoltage > 0))
		{
			AddFault(KSF_WrongSupply, psPin, "its ", psPin->pcPin->GetName(), " is on a supply");
		}
	}
	if (psChip == NULL)
	{
		return;
	}
	if (psSupply->bGround && psSupply->bVoltage)
	{
		AddFault(KSF_SuppliesJoined, psChip, "a supply and a ground are joined on its ", psChip->pcPin->GetName(), "");
	}
	else if (psSupply->bTwoVoltages)
	{
		snprintf(szVoltages, sizeof(szVoltages), "supplies of %gV and %gV are joined on its ", psSupply->fVoltage, psSupply->fOther);
		AddFault(KSF_SuppliesJoined, psChip, szVoltages, psChip->pcPin->GetName(), "");
	}
	if (psSupply->uiSources > 1)
	{
		AddFault(KSF_TwoSources, psChip, "two regulators' outputs are joined on its ", psChip->pcPin->GetName(), "");
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::AddFault(EKicadSchemFault eFault, SKicadSchemDesignPin* psPin, const char* szBefore, const char* szName, const char* szAfter)
{
	CChars	szText;

	szText.Init(szBefore);
	szText.Append(szName);
	szText.Append(szAfter);
	mpcFaults->Add(eFault, mpcDesign, psPin, szText.Text());
	szText.Kill();
}

