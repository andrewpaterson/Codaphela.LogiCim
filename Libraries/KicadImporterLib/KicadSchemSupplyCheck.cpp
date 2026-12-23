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
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/Voltage.h"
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
	//noinspection HelperBypassed: IsSamePath compares paths; these are names.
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
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcFaults = pcFaults;
	masSupplies.Init();
	mcRails.Init();
	mabSupplied.Init();
	mafVoltages.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::Kill(void)
{
	mafVoltages.Kill();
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
			//noinspection HelperBypassed: IsSamePath compares paths; these are names.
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
// Makes one rail of the nets that beads, inductors, fuses, diodes and
// switches join: a power switch is taken as on.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::JoinRails(void)
{
	EKicadSchemPart	aeParts[] = { KSP_Series, KSP_Diode, KSP_Switch };
	size			uiNet;

	mpcDesign->JoinAcross(aeParts, sizeof(aeParts) / sizeof(EKicadSchemPart), &mcRails);

	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		*mabSupplied.Add() = false;
		*mafVoltages.Add() = NoVoltage();
	}
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		//noinspection HelperBypassed: it is set here, which IsSupplied only reads.
		*mabSupplied.Get(mcRails.Find(uiNet)) |= masSupplies.Get(uiNet)->bSupplied;
	}
	FindVoltages();
}


//////////////////////////////////////////////////////////////////////////
//
// Each rail's voltage, by its nets' names.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemSupplyCheck::FindVoltages(void)
{
	SKicadSchemNetSupply*	psSupply;
	float32*				pfVoltage;
	CArrayTemplate<bool>	abTwo;
	size					uiNet;

	abTwo.Init();
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		*abTwo.Add() = false;
	}
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		psSupply = masSupplies.Get(uiNet);
		if (psSupply->bVoltage)
		{
			pfVoltage = mafVoltages.Get(mcRails.Find(uiNet));
			*abTwo.Get(mcRails.Find(uiNet)) |= psSupply->bTwoVoltages || (IsVoltage(*pfVoltage) && (*pfVoltage != psSupply->fVoltage));
			*pfVoltage = psSupply->fVoltage;
		}
	}
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		*mafVoltages.Get(uiNet) = *abTwo.Get(uiNet) ? NoVoltage() : *mafVoltages.Get(uiNet);
	}
	abTwo.Kill();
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
	size									uiNet;
	size									i;

	asPins.Init();
	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		for (i = 0; (i < mpcDesign->GetNet(uiNet)->uiNumPins) && !IsSupplied(uiNet); i++)
		{
			psPin = mpcDesign->GetNetPin(uiNet, i);
			if (IsKicadSchemSupplyPin(psPin) || IsKicadSchemGroundPin(psPin))
			{
				asPins.Add(psPin);
				asPins.Tail()->uiNet = mcRails.Find(uiNet);
			}
		}
	}
	mpcFaults->AddFirsts(KSF_NoSupply, mpcDesign, &asPins, "nothing supplies its ", "rail");
	asPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the net is a ground or a supply by its names, and whether anything
// supplies the rail it's on.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemSupplyCheck::IsGround(size uiNet) { return masSupplies.Get(uiNet)->bGround; }
bool CKicadSchemSupplyCheck::IsSupply(size uiNet) { return masSupplies.Get(uiNet)->bVoltage; }
bool CKicadSchemSupplyCheck::IsSupplied(size uiNet) { return *mabSupplied.Get(mcRails.Find(uiNet)); }


//////////////////////////////////////////////////////////////////////////
//
// The voltage of the rail the net is on, NaN if it isn't known.
//
//////////////////////////////////////////////////////////////////////////
float32 CKicadSchemSupplyCheck::GetVoltage(size uiNet) { return *mafVoltages.Get(mcRails.Find(uiNet)); }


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

