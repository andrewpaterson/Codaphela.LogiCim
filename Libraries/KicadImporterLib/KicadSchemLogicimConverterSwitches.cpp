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
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/SwitchDebouncer.h"
#include "MicroprocessorLib/PowerSwitchPins.h"
#include "MicroprocessorLib/SegmentDisplayPins.h"
#include "LogicimLib/ComponentPlacement.h"
#include "LogicimLib/ContactSwitchView.h"
#include "LogicimLib/PowerSwitchView.h"
#include "LogicimLib/SegmentDisplayView.h"
#include "LogicimLib/SwitchDebouncerView.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemLogicimConverter.h"


//The HCP65's switches: for each contact the numbers of the pins on each side of it, those of one side joined inside the
//switch by a +.
struct SKicadSchemSwitchPart
{
	const char*		szPart;
	int32			iContacts;
	const char*		szPinsA;
	const char*		szPinsB;
};
static SKicadSchemSwitchPart gasKicadSchemSwitchParts[] =
{
	{ "DTS-62N", 1, "1+2", "3+4" },
	{ "GPTS203211B", 1, "1", "2" },
	{ "218-6LPST", 6, "1,2,3,4,5,6", "12,11,10,9,8,7" },
	{ "NDS-01V", 1, "1", "2" },
	{ "NDS-02V", 2, "1,2", "4,3" },
};


//Its segment displays, by their datasheets: a KCPSA04-107's symbol calls its common anode a cathode.
struct SKicadSchemDisplayPart
{
	const char*		szPart;
	int32			iDigits;
	bool			bFourteen;
	bool			bCommonAnode;
};
static SKicadSchemDisplayPart gasKicadSchemDisplayParts[] =
{
	{ "KCDC03", 2, false, false },
	{ "KCPSA04", 1, true, true },
};


//////////////////////////////////////////////////////////////////////////
//
// The part of the table that the value starts with, NULL if none.
//
//////////////////////////////////////////////////////////////////////////
template<class M>
static M* FindKicadSchemPart(M* asParts, size uiParts, const char* szValue)
{
	size	i;

	for (i = 0; i < uiParts; i++)
	{
		if (IsKicadSchemPartValue(szValue, asParts[i].szPart))
		{
			return &asParts[i];
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Which contact of a side's pins ("1+2", "1,2,3") the pin with the number is
// on, ARRAY_ELEMENT_NOT_FOUND if none.
//
//////////////////////////////////////////////////////////////////////////
static size FindKicadSchemSwitchContact(const char* szPins, const char* szNumber)
{
	CChars			szContacts;
	CArrayChars		aszContacts;
	CArrayChars		aszLinked;
	size			uiContact;
	size			i;

	uiContact = ARRAY_ELEMENT_NOT_FOUND;
	szContacts.Init(szPins);
	aszContacts.Init();
	szContacts.Split(&aszContacts, ',');
	for (i = 0; (i < aszContacts.NumElements()) && (uiContact == ARRAY_ELEMENT_NOT_FOUND); i++)
	{
		aszLinked.Init();
		aszContacts.Get(i)->Split(&aszLinked, '+');
		if (aszLinked.Contains(szNumber))
		{
			uiContact = i;
		}
		aszLinked.Kill();
	}
	aszContacts.Kill();
	szContacts.Kill();
	return uiContact;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether anything else is on the pin's net, or a label names it.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsPinJoined(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin)
{
	CKicadSchemNet*	pcNet;

	pcNet = GetKicadSchemPinNet(mpcNetlist, pcSymbol, pcPin);
	return (pcNet != NULL) && ((pcNet->NumPins() > 1) || (pcNet->GetNameSource() != KSNNS_Pin));
}


//////////////////////////////////////////////////////////////////////////
//
// A switch on the list as one with its contacts open, as every one of its
// pins is numbered there: a DIP switch's pins aren't named.  False if the symbol
// isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddSwitch(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	SKicadSchemSwitchPart*	psPart;
	CContactSwitchView*		pcView;
	CKicadSchemLibPin*		pcPin;
	size					uiItem;
	size					uiContact;
	size					i;
	size					j;
	const char*				szSide;
	CChars					szPort;

	psPart = FindKicadSchemPart(gasKicadSchemSwitchParts, sizeof(gasKicadSchemSwitchParts) / sizeof(SKicadSchemSwitchPart), pcSymbol->GetValue());
	if (psPart == NULL)
	{
		return false;
	}
	pcView = NewMalloc<CContactSwitchView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference(), psPart->iContacts, 0);
	uiItem = AddPartView(pcView, pcSymbol);
	//Those joined to something first: a side with two pins may have only the second wired.
	for (i = 0; i < pcLibSymbol->NumPins() * 2; i++)
	{
		j = i % pcLibSymbol->NumPins();
		pcPin = pcLibSymbol->GetPin(j);
		szSide = "A";
		uiContact = FindKicadSchemSwitchContact(psPart->szPinsA, pcPin->GetNumber());
		if (uiContact == ARRAY_ELEMENT_NOT_FOUND)
		{
			szSide = "B";
			uiContact = FindKicadSchemSwitchContact(psPart->szPinsB, pcPin->GetNumber());
		}
		if (pcSymbol->IsUnitPin(pcPin) && (uiContact != ARRAY_ELEMENT_NOT_FOUND) && ((i != j) || IsPinJoined(pcSymbol, pcPin)))
		{
			szPort.Init();
			CPins::CalculateGroupPortName(&szPort, uiContact, psPart->iContacts, szSide, 0, 1);
			AddLinkedPinTerminal(pcSymbol, pcPin, pcView->GetPortView(szPort.Text()), uiItem);
			szPort.Kill();
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A MAX6816 as a switch debouncer.  False if the symbol isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddSwitchDebouncer(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	CSwitchDebouncerView*	pcView;
	size					uiItem;

	if (!IsKicadSchemPartValue(pcSymbol->GetValue(), "MAX6816"))
	{
		return false;
	}
	pcView = NewMalloc<CSwitchDebouncerView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference(), PLACED_FAMILY, false, NanosecondsToTime((int64)SWITCH_DEBOUNCER_TIME));
	uiItem = AddPartView(pcView, pcSymbol);
	AddNamedPinTerminals(pcSymbol, pcLibSymbol, pcView, uiItem);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A BV1LB150 as a low side switch.  False if the symbol isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddPowerSwitch(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	CPowerSwitchView*	pcView;
	size				uiItem;

	if (!IsKicadSchemPartValue(pcSymbol->GetValue(), "BV1LB150"))
	{
		return false;
	}
	pcView = NewMalloc<CPowerSwitchView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference());
	uiItem = AddPartView(pcView, pcSymbol);
	AddNamedPinTerminals(pcSymbol, pcLibSymbol, pcView, uiItem);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The port of a display's pin: its "E-Seg_{(Left)}" is the first of two
// digits' segment E, "Dot" is the point and a cathode or an anode the
// common.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemDisplayPort(CChars* pszPort, const char* szPin, size uiDigits)
{
	CChars		szSegment;
	const char*	szDash;

	szDash = strstr(szPin, "-Seg");
	szSegment.Init();
	if (szDash != NULL)
	{
		szSegment.AppendSubString(szPin, szDash);
	}
	else
	{
		szSegment.Append(StringStartsWith(szPin, "Dot") ? "DP" : SEGMENT_DISPLAY_PIN_COMMON);
	}
	CPins::CalculateGroupPortName(pszPort, (strstr(szPin, "Right") != NULL) ? 1 : 0, uiDigits, szSegment.Text(), 0, 1);
	szSegment.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A segment display on the list.  False if the symbol isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddSegmentDisplay(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	SKicadSchemDisplayPart*	psPart;
	CSegmentDisplayView*	pcView;
	CPortView*				pcPortView;
	size					uiItem;
	size					i;
	CChars					szPort;

	psPart = FindKicadSchemPart(gasKicadSchemDisplayParts, sizeof(gasKicadSchemDisplayParts) / sizeof(SKicadSchemDisplayPart), pcSymbol->GetValue());
	if (psPart == NULL)
	{
		return false;
	}
	pcView = NewMalloc<CSegmentDisplayView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference(), psPart->iDigits, psPart->bFourteen, psPart->bCommonAnode);
	uiItem = AddPartView(pcView, pcSymbol);
	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		szPort.Init();
		GetKicadSchemDisplayPort(&szPort, pcLibSymbol->GetPin(i)->GetName(), psPart->iDigits);
		pcPortView = pcView->GetPortView(szPort.Text());
		if (pcSymbol->IsUnitPin(pcLibSymbol->GetPin(i)) && (pcPortView != NULL))
		{
			AddLinkedPinTerminal(pcSymbol, pcLibSymbol->GetPin(i), pcPortView, uiItem);
		}
		szPort.Kill();
	}
	return true;
}

