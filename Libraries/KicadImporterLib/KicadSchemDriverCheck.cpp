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
#include "BaseLib/StringHelper.h"
#include "KicadSchemBoardFiles.h"
#include "KicadSchemPassives.h"
#include "KicadSchemDriverCheck.h"


//What a chip's input does to its other pins, by its name.
enum EKicadSchemControl
{
	KSC_None,
	KSC_Enable,  //OE, or EN: its outputs are on.
	KSC_BusEnable,  //A processor's BE, for its outputs that are said to be always on too.
	KSC_Select,  //A memory's CE or CS.
	KSC_Write,  //A memory's WE: its outputs are off.
	KSC_Direction,  //A transceiver's DIR.
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemDigit(char c) { return (c >= '0') && (c <= '9'); }


//////////////////////////////////////////////////////////////////////////
//
// What the chip's pin of the name controls: "~{OE}", "~{1OE}", "1~{OE}",
// "~{OE2}", "1DIR"...  The digits before the letters are the pins it's for,
// into pszGroup (initialised), empty for all of them; pbLow is whether it's on
// when low.  A pin that is something else too ("IN9/~{OE}") is that.
//
//////////////////////////////////////////////////////////////////////////
static EKicadSchemControl GetKicadSchemControl(const char* szName, CChars* pszGroup, bool* pbLow)
{
	struct SNamedControl
	{
		const char*			szName;
		EKicadSchemControl	eControl;
	};
	static const SNamedControl	asControls[] = { { "OE", KSC_Enable }, { "EN", KSC_Enable }, { "BE", KSC_BusEnable }, { "CE", KSC_Select }, { "CS", KSC_Select }, { "WE", KSC_Write }, { "DIR", KSC_Direction } };
	CChars				szPlain;
	const char*			sz;
	size				uiLength;
	size				i;
	EKicadSchemControl	eControl;

	szPlain.Init(szName);
	*pbLow = szPlain.Contains("~{");
	szPlain.Replace("~{", "");
	szPlain.Replace("}", "");
	sz = szPlain.Text();
	for (uiLength = 0; IsKicadSchemDigit(sz[uiLength]); uiLength++)
	{
	}
	pszGroup->Clear();
	pszGroup->AppendSubString(sz, 0, uiLength);
	sz = &sz[uiLength];
	eControl = KSC_None;
	for (i = 0; i < sizeof(asControls) / sizeof(SNamedControl); i++)
	{
		uiLength = StrLen(asControls[i].szName);
		//Nothing after it but a number, or a note in brackets, "EN(TSC)".
		if ((strncmp(sz, asControls[i].szName, uiLength) == 0) && ((sz[uiLength] == '\0') || (sz[uiLength] == '(') || IsKicadSchemDigit(sz[uiLength])) && !szPlain.Contains("/"))
		{
			eControl = asControls[i].eControl;
		}
	}
	szPlain.Kill();
	return eControl;
}


//////////////////////////////////////////////////////////////////////////
//
// What the pin of a 74 series chip whose symbol only says its pins are passive
// does, by its name: a gate's "1Y", or its "1A" to "1D".
//
//////////////////////////////////////////////////////////////////////////
static EKicadSchemDrive GetKicadSchemGateDrive(SKicadSchemDesignPin* psPin)
{
	const char*	sz;

	sz = psPin->pcPin->GetName();
	if ((strncmp(psPin->pcSymbol->GetValue(), "74", 2) != 0) || (sz == NULL))
	{
		return KSDR_Sometimes;
	}
	sz += IsKicadSchemDigit(sz[0]) ? 1 : 0;
	if ((sz[0] == '\0') || (sz[1] != '\0'))
	{
		return KSDR_Sometimes;
	}
	return (sz[0] == 'Y') ? KSDR_Always : (((sz[0] >= 'A') && (sz[0] <= 'D')) ? KSDR_Input : KSDR_Sometimes);
}


//////////////////////////////////////////////////////////////////////////
//
// What the pin does, by its symbol's type for it.
//
//////////////////////////////////////////////////////////////////////////
static EKicadSchemDrive GetKicadSchemPinDrive(SKicadSchemDesignPin* psPin)
{
	if (IsKicadSchemSupplyPin(psPin) || IsKicadSchemGroundPin(psPin) || IsKicadSchemSupplyOutput(psPin))
	{
		return KSDR_Nothing;
	}
	switch (psPin->pcPin->GetType())
	{
	case KSPT_Input:
		return KSDR_Input;
	case KSPT_Output:
		return KSDR_Always;
	case KSPT_NoConnect:
	case KSPT_Free:
	case KSPT_PowerIn:
		return KSDR_Nothing;
	case KSPT_Passive:
		return GetKicadSchemGateDrive(psPin);
	default:
		return KSDR_Sometimes;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The digits a pin's name starts with, and the letter after them: "1A0"'s are
// "1" and 'A'.
//
//////////////////////////////////////////////////////////////////////////
static char GetKicadSchemPinGroup(const char* szName, CChars* pszGroup)
{
	size	uiLength;

	for (uiLength = 0; IsKicadSchemDigit(szName[uiLength]); uiLength++)
	{
	}
	pszGroup->Clear();
	pszGroup->AppendSubString(szName, 0, uiLength);
	return szName[uiLength];
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcSupplies = pcSupplies;
	mpcFaults = pcFaults;
	masPins.Init();
	masResistors.Init();
	maeTies.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::Kill(void)
{
	maeTies.Kill();
	masResistors.Kill();
	masPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The supplies are checked before (CKicadSchemSupplyCheck::Check).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::Check(void)
{
	FindPins();
	FindResistors();
	FindTies();
	FindControls();
	CheckInputs();
	CheckOutputs();
}


//////////////////////////////////////////////////////////////////////////
//
// Each chip's pins together, in order of their numbers.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemDrivePins(const void* pvPin1, const void* pvPin2)
{
	SKicadSchemDesignPin*	psPin1;
	SKicadSchemDesignPin*	psPin2;
	int						iResult;

	psPin1 = ((SKicadSchemDrivePin*)pvPin1)->psPin;
	psPin2 = ((SKicadSchemDrivePin*)pvPin2)->psPin;
	iResult = CompareKicadSchemPinSymbols(psPin1, psPin2);
	return (iResult != 0) ? iResult : StringCompare(psPin1->pcPin->GetNumber(), psPin2->pcPin->GetNumber());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::FindPins(void)
{
	SKicadSchemDesignPin*	psPin;
	SKicadSchemDrivePin*	psDrive;
	size					uiNet;
	size					i;

	for (uiNet = 0; uiNet < mpcDesign->NumNets(); uiNet++)
	{
		for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
		{
			psPin = mpcDesign->GetNetPin(uiNet, i);
			if (psPin->ePart == KSP_Chip)
			{
				psDrive = masPins.Add();
				psDrive->psPin = psPin;
				psDrive->eDrive = GetKicadSchemPinDrive(psPin);
			}
		}
	}
	masPins.QuickSort(CompareKicadSchemDrivePins);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::FindResistors(void)
{
	CArrayKicadSchemPassiveElement	asElements;
	SKicadSchemPassiveElement*		psElement;
	SKicadSchemDriveResistor*		psResistor;
	SKicadSchemPlace*				psPlace;
	size							uiPlace;
	size							i;

	for (uiPlace = 0; uiPlace < mpcDesign->NumPlaces(); uiPlace++)
	{
		psPlace = mpcDesign->GetPlace(uiPlace);
		asElements.Init();
		GetKicadSchemPassiveElements(&psPlace->psRead->cFile, &psPlace->psRead->cNetlist, true, &asElements);
		for (i = 0; i < asElements.NumElements(); i++)
		{
			psElement = asElements.Get(i);
			if ((psElement->apcNets[0] != NULL) && (psElement->apcNets[1] != NULL))
			{
				psResistor = masResistors.Add();
				psResistor->auiNets[0] = mpcDesign->FindNet(uiPlace, psElement->apcNets[0]);
				psResistor->auiNets[1] = mpcDesign->FindNet(uiPlace, psElement->apcNets[1]);
			}
		}
		asElements.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::FindTies(void)
{
	size	i;

	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		*maeTies.Add() = mpcSupplies->IsGround(i) ? KST_Low : (mpcSupplies->IsSupply(i) ? KST_High : KST_None);
	}
	FindTiesByResistors();
}


//////////////////////////////////////////////////////////////////////////
//
// A net that nothing can drive is tied by the resistors on it to supplies, if
// those pull it one way.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::FindTiesByResistors(void)
{
	CArrayTemplate<bool>			abDriven;
	CArrayTemplate<EKicadSchemTie>	aeSupplies;
	CArrayTemplate<bool>			abBothWays;
	SKicadSchemDesignPin*			psPin;
	EKicadSchemTie					eSupply;
	size							uiNet;
	size							i;
	size							j;

	abDriven.Init();
	aeSupplies.Init();
	abBothWays.Init();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		aeSupplies.Add(maeTies.Get(i));
		*abDriven.Add() = *maeTies.Get(i) != KST_None;
		*abBothWays.Add() = false;
		for (j = 0; j < mpcDesign->GetNet(i)->uiNumPins; j++)
		{
			psPin = mpcDesign->GetNetPin(i, j);
			*abDriven.Get(i) |= (psPin->ePart == KSP_Outside) || (psPin->ePart == KSP_Switch) || (psPin->ePart == KSP_Transistor) || (psPin->ePart == KSP_Diode);
		}
	}
	for (i = 0; i < masPins.NumElements(); i++)
	{
		*abDriven.Get(masPins.Get(i)->psPin->uiNet) |= masPins.Get(i)->eDrive >= KSDR_Sometimes;
	}
	for (i = 0; i < masResistors.NumElements(); i++)
	{
		for (j = 0; j < 2; j++)
		{
			uiNet = masResistors.Get(i)->auiNets[j];
			eSupply = *aeSupplies.Get(masResistors.Get(i)->auiNets[1 - j]);
			if (!*abDriven.Get(uiNet) && (eSupply != KST_None))
			{
				*abBothWays.Get(uiNet) |= (*maeTies.Get(uiNet) != KST_None) && (*maeTies.Get(uiNet) != eSupply);
				*maeTies.Get(uiNet) = eSupply;
			}
		}
	}
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		*maeTies.Get(i) = *abBothWays.Get(i) ? KST_None : *maeTies.Get(i);
	}
	abBothWays.Kill();
	aeSupplies.Kill();
	abDriven.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What each chip's outputs do with its enables and direction as they're tied.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::FindControls(void)
{
	CArrayTemplate<EKicadSchemDrive>	aeDrives;
	size								uiFirst;
	size								uiNumPins;
	size								i;

	for (uiFirst = 0; uiFirst < masPins.NumElements(); uiFirst += uiNumPins)
	{
		uiNumPins = 1;
		while ((uiFirst + uiNumPins < masPins.NumElements()) && (CompareKicadSchemPinSymbols(masPins.Get(uiFirst)->psPin, masPins.Get(uiFirst + uiNumPins)->psPin) == 0))
		{
			uiNumPins++;
		}
		aeDrives.Init();
		for (i = 0; i < uiNumPins; i++)
		{
			*aeDrives.Add() = GetControlled(uiFirst + i, uiFirst, uiNumPins);
		}
		for (i = 0; i < uiNumPins; i++)
		{
			masPins.Get(uiFirst + i)->eDrive = *aeDrives.Get(i);
		}
		aeDrives.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
EKicadSchemTie CKicadSchemDriverCheck::GetTie(size uiPin) { return *maeTies.Get(masPins.Get(uiPin)->psPin->uiNet); }


//////////////////////////////////////////////////////////////////////////
//
// What the pin does, with the enables and direction of its chip, whose pins are
// uiNumPins from uiFirst.  A bus switch, which has the A and B pins of a
// transceiver but no DIR, drives nothing itself.
//
//////////////////////////////////////////////////////////////////////////
EKicadSchemDrive CKicadSchemDriverCheck::GetControlled(size uiPin, size uiFirst, size uiNumPins)
{
	EKicadSchemDrive	eDrive;
	EKicadSchemPinType	eType;
	EKicadSchemControl	eControl;
	EKicadSchemTie		eTie;
	EKicadSchemTie		eDirection;
	CChars				szGroup;
	CChars				szFor;
	char				cLetter;
	bool				bLow;
	bool				bOff;
	bool				bAllOn;
	bool				bEnable;
	bool				bDirection;
	bool				bSelectedOff;
	bool				bMemory;
	bool				bReadOnly;
	size				i;

	eDrive = masPins.Get(uiPin)->eDrive;
	eType = masPins.Get(uiPin)->psPin->pcPin->GetType();
	if ((eDrive < KSDR_Sometimes) || ((eType != KSPT_TriState) && (eType != KSPT_Bidirectional) && (eType != KSPT_Output)))
	{
		return eDrive;
	}
	szGroup.Init();
	szFor.Init();
	cLetter = GetKicadSchemPinGroup(masPins.Get(uiPin)->psPin->pcPin->GetName(), &szGroup);
	bOff = false;
	bAllOn = true;
	bEnable = false;
	bDirection = false;
	eDirection = KST_None;
	bMemory = false;
	bReadOnly = true;
	bSelectedOff = false;
	for (i = uiFirst; i < uiFirst + uiNumPins; i++)
	{
		eControl = (masPins.Get(i)->eDrive == KSDR_Input) ? GetKicadSchemControl(masPins.Get(i)->psPin->pcPin->GetName(), &szFor, &bLow) : KSC_None;
		if ((eControl == KSC_None) || ((eType == KSPT_Output) != (eControl == KSC_BusEnable)) || (!szFor.Empty() && !szFor.Equals(szGroup)))
		{
			continue;
		}
		eTie = GetTie(i);
		if ((eControl == KSC_Enable) || (eControl == KSC_BusEnable))
		{
			bEnable = true;
			bOff |= eTie == (bLow ? KST_High : KST_Low);
			bAllOn &= eTie == (bLow ? KST_Low : KST_High);
		}
		else if (eControl == KSC_Select)
		{
			bSelectedOff |= eTie == (bLow ? KST_High : KST_Low);
			bReadOnly &= eTie == (bLow ? KST_Low : KST_High);
		}
		else if (eControl == KSC_Write)
		{
			bMemory = true;
			bReadOnly &= eTie == (bLow ? KST_High : KST_Low);
		}
		else
		{
			bDirection = true;
			eDirection = eTie;
		}
	}
	szFor.Kill();
	szGroup.Kill();

	if (eType == KSPT_Output)
	{
		return bOff ? KSDR_Nothing : ((bEnable && !bAllOn) ? KSDR_Sometimes : eDrive);
	}
	if (bOff || (bMemory && bSelectedOff))
	{
		return KSDR_Nothing;
	}
	if ((cLetter == 'A') || (cLetter == 'B'))
	{
		if (!bDirection || (eDirection == KST_None))
		{
			return eDrive;
		}
		if ((eDirection == KST_High) == (cLetter == 'A'))
		{
			return KSDR_Input;
		}
	}
	return (bEnable && bAllOn && (!bMemory || bReadOnly)) ? KSDR_Always : eDrive;
}


//////////////////////////////////////////////////////////////////////////
//
// An input on a net that nothing drives, nor any net that a resistor, a bead, a
// diode, a switch or a transistor joins to it, is a fault.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::CheckInputs(void)
{
	EKicadSchemPart							aeParts[] = { KSP_Series, KSP_Diode, KSP_Switch, KSP_Transistor };
	CUnionFind								cGroups;
	CArrayTemplate<bool>					abDriven;
	CArrayTemplate<SKicadSchemDesignPin>	asPins;
	size									i;
	size									j;

	cGroups.Init();
	mpcDesign->JoinAcross(aeParts, sizeof(aeParts) / sizeof(EKicadSchemPart), &cGroups);
	for (i = 0; i < masResistors.NumElements(); i++)
	{
		cGroups.Join(masResistors.Get(i)->auiNets[0], masResistors.Get(i)->auiNets[1]);
	}

	abDriven.Init();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		*abDriven.Add() = false;
	}
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		*abDriven.Get(cGroups.Find(i)) |= mpcSupplies->IsGround(i) || mpcSupplies->IsSupply(i) || mpcSupplies->IsSupplied(i);
		for (j = 0; j < mpcDesign->GetNet(i)->uiNumPins; j++)
		{
			*abDriven.Get(cGroups.Find(i)) |= mpcDesign->GetNetPin(i, j)->ePart == KSP_Outside;
		}
	}
	for (i = 0; i < masPins.NumElements(); i++)
	{
		*abDriven.Get(cGroups.Find(masPins.Get(i)->psPin->uiNet)) |= masPins.Get(i)->eDrive >= KSDR_Sometimes;
	}

	asPins.Init();
	for (i = 0; i < masPins.NumElements(); i++)
	{
		if ((masPins.Get(i)->eDrive == KSDR_Input) && !*abDriven.Get(cGroups.Find(masPins.Get(i)->psPin->uiNet)))
		{
			asPins.Add(masPins.Get(i)->psPin);
		}
	}
	mpcFaults->AddFirsts(KSF_NotDriven, mpcDesign, &asPins, "nothing drives or pulls its ", "net");
	asPins.Kill();
	abDriven.Kill();
	cGroups.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::CheckOutputs(void)
{
	CArrayTemplatePtr<SKicadSchemDesignPin>	apsFirsts;
	SKicadSchemDesignPin*					psFirst;
	size									uiNet;
	size									i;

	apsFirsts.Init();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		apsFirsts.Add(NULL);
	}
	for (i = 0; i < masPins.NumElements(); i++)
	{
		if (masPins.Get(i)->eDrive == KSDR_Always)
		{
			uiNet = masPins.Get(i)->psPin->uiNet;
			psFirst = apsFirsts.GetPtr(uiNet);
			CheckOutput(i, &psFirst);
			apsFirsts.SetPtr(uiNet, psFirst);
		}
	}
	apsFirsts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the output is on what its own input makes it: an unused half of a
// buffer with both its sides on a ground.  "1B0"'s input is the chip's "1A0",
// as "1Y0"'s is.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemDriverCheck::IsHeldTheSame(size uiPin)
{
	SKicadSchemDesignPin*	psPin;
	CChars					szInput;
	size					uiLetter;
	size					i;
	bool					bSame;

	psPin = masPins.Get(uiPin)->psPin;
	szInput.Init(psPin->pcPin->GetName());
	for (uiLetter = 0; IsKicadSchemDigit(szInput.Text()[uiLetter]); uiLetter++)
	{
	}
	bSame = false;
	if ((szInput.Text()[uiLetter] == 'Y') || (szInput.Text()[uiLetter] == 'B') || (szInput.Text()[uiLetter] == 'A'))
	{
		szInput.SetChar(uiLetter, (szInput.Text()[uiLetter] == 'A') ? 'B' : 'A');
		for (i = uiPin; (i > 0) && (CompareKicadSchemPinSymbols(masPins.Get(i - 1)->psPin, psPin) == 0); i--)
		{
		}
		for (; (i < masPins.NumElements()) && (CompareKicadSchemPinSymbols(masPins.Get(i)->psPin, psPin) == 0); i++)
		{
			bSame |= (masPins.Get(i)->eDrive == KSDR_Input) && szInput.Equals(masPins.Get(i)->psPin->pcPin->GetName()) && (GetTie(i) != KST_None) && (GetTie(i) == GetTie(uiPin));
		}
	}
	szInput.Kill();
	return bSame;
}


//////////////////////////////////////////////////////////////////////////
//
// An output that's always on, on a supply or joined to *ppsFirst, the first
// such output on the net (NULL for none yet, then this one).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDriverCheck::CheckOutput(size uiPin, SKicadSchemDesignPin** ppsFirst)
{
	SKicadSchemDesignPin*	psPin;
	CChars					szText;
	CChars					szBoard;

	psPin = masPins.Get(uiPin)->psPin;
	szText.Init("its ");
	szText.Append(psPin->pcPin->GetName());
	if (mpcSupplies->IsGround(psPin->uiNet) || mpcSupplies->IsSupply(psPin->uiNet))
	{
		if (!IsHeldTheSame(uiPin))
		{
			szText.Append(mpcSupplies->IsGround(psPin->uiNet) ? " is on a ground" : " is on a supply");
			mpcFaults->Add(KSF_OutputOnSupply, mpcDesign, psPin, szText.Text());
		}
	}
	else if (*ppsFirst == NULL)
	{
		*ppsFirst = psPin;
	}
	else
	{
		szText.Append(" is joined to ");
		szText.Append((*ppsFirst)->pcSymbol->GetReference());
		szText.Append(" pin ");
		szText.Append((*ppsFirst)->pcPin->GetNumber());
		if ((*ppsFirst)->uiPlace != psPin->uiPlace)
		{
			GetKicadSchemBoardName(mpcDesign->GetPlace((*ppsFirst)->uiPlace)->GetSchematic(), &szBoard);
			szText.Append((mpcDesign->GetPlace((*ppsFirst)->uiPlace)->psRead == mpcDesign->GetPlace(psPin->uiPlace)->psRead) ? " of another " : " of ");
			szText.Append(szBoard);
			szBoard.Kill();
		}
		szText.Append(", and both are always on");
		mpcFaults->Add(KSF_OutputsJoined, mpcDesign, psPin, szText.Text());
	}
	szText.Kill();
}

