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
#include "MicroprocessorLib/PartDatasheets.h"
#include "KicadSchemFaults.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemPinoutCheck.h"


//////////////////////////////////////////////////////////////////////////
//
// The pin's name as it's compared: without its bar, subscripts and brackets,
// in capitals, and "5.0VOut" as "VOUT".  pszPlain is initialised here.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemPlainPinName(const char* szName, CChars* pszPlain)
{
	size	i;

	for (i = 0; IsKicadSchemDigit(szName[i]) || (szName[i] == '.'); i++)
	{
	}
	if ((szName[i] != 'V') || (szName[i + 1] == '\0'))
	{
		i = 0;
	}
	pszPlain->Init();
	for (; szName[i] != '\0'; i++)
	{
		if (strchr("~{}()_./ ", szName[i]) == NULL)
		{
			pszPlain->Append(szName[i]);
		}
	}
	pszPlain->UpperCase();
}


//////////////////////////////////////////////////////////////////////////
//
// The part's number: its value, or its library symbol's name if it's drawn
// with none.
//
//////////////////////////////////////////////////////////////////////////
static const char* GetKicadSchemPartNumber(CKicadSchemSymbol* pcSymbol)
{
	const char*	szName;

	//noinspection HelperBypassed: IsSamePath compares paths; this is a part's number.
	if (!StrEmpty(pcSymbol->GetValue()) && (StringCompare(pcSymbol->GetValue(), "~") != 0))
	{
		return pcSymbol->GetValue();
	}
	szName = strchr(pcSymbol->GetLibId(), ':');
	return (szName != NULL) ? &szName[1] : pcSymbol->GetLibId();
}


//////////////////////////////////////////////////////////////////////////
//
// By place, part number, reference and pin.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemPartPins(const void* pvPin1, const void* pvPin2)
{
	SKicadSchemDesignPin*	psPin1;
	SKicadSchemDesignPin*	psPin2;
	int						iResult;

	psPin1 = (SKicadSchemDesignPin*)pvPin1;
	psPin2 = (SKicadSchemDesignPin*)pvPin2;
	if (psPin1->uiPlace != psPin2->uiPlace)
	{
		return (psPin1->uiPlace < psPin2->uiPlace) ? -1 : 1;
	}
	iResult = StringCompare(GetKicadSchemPartNumber(psPin1->pcSymbol), GetKicadSchemPartNumber(psPin2->pcSymbol));
	iResult = (iResult != 0) ? iResult : CompareNumberedNames(psPin1->pcSymbol->GetReference(), psPin2->pcSymbol->GetReference());
	return (iResult != 0) ? iResult : CompareNumberedNames(psPin1->pcPin->GetNumber(), psPin2->pcPin->GetNumber());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemPinoutCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcFaults = pcFaults;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemPinoutCheck::Kill(void)
{
	mpcFaults = NULL;
	mpcDesign = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The parts of one number are drawn with one symbol, so the first of them at
// each place is checked.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemPinoutCheck::Check(void)
{
	CArrayTemplate<SKicadSchemDesignPin>	asPins;
	SKicadSchemDesignPin*					psPin;
	SKicadSchemDesignPin*					psFirst;
	size									uiNumPins;
	size									i;
	size									j;

	asPins.Init();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		for (j = 0; j < mpcDesign->GetNet(i)->uiNumPins; j++)
		{
			psPin = mpcDesign->GetNetPin(i, j);
			if ((psPin->ePart != KSP_Nothing) && (psPin->ePart != KSP_Resistor) && (psPin->ePart != KSP_Capacitor))
			{
				asPins.Add(psPin);
			}
		}
	}
	asPins.QuickSort(CompareKicadSchemPartPins);

	psFirst = NULL;
	for (i = 0; i < asPins.NumElements(); i += uiNumPins)
	{
		psPin = asPins.Get(i);
		for (uiNumPins = 1; (i + uiNumPins < asPins.NumElements()) && (CompareKicadSchemPinSymbols(psPin, &psPin[uiNumPins]) == 0); uiNumPins++)
		{
		}
		//noinspection HelperBypassed: IsSamePath compares paths; these are part numbers.
		if ((psFirst == NULL) || (psFirst->uiPlace != psPin->uiPlace) || (StringCompare(GetKicadSchemPartNumber(psFirst->pcSymbol), GetKicadSchemPartNumber(psPin->pcSymbol)) != 0))
		{
			CheckPart(psPin, uiNumPins);
			psFirst = psPin;
		}
	}
	asPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pins are one symbol's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemPinoutCheck::CheckPart(SKicadSchemDesignPin* psPins, size uiNumPins)
{
	const SPartDatasheet*		psDatasheet;
	SKicadSchemDesignPin*	psWrong;
	CChars					szNames;
	CChars					szText;
	size					uiWrong;
	size					i;

	psDatasheet = FindPartDatasheet(GetKicadSchemPartNumber(psPins->pcSymbol));
	if (psDatasheet == NULL)
	{
		if (IsNeeded(psPins, uiNumPins))
		{
			mpcFaults->AddNoPinout(GetKicadSchemPartNumber(psPins->pcSymbol));
		}
		return;
	}

	psWrong = NULL;
	uiWrong = 0;
	szText.Init();
	for (i = 0; i < uiNumPins; i++)
	{
		if (!psDatasheet->GetPin(psPins[i].pcPin->GetNumber(), &szNames))
		{
			continue;
		}
		if (!IsPinRight(psDatasheet, &psPins[i], szNames.Text()))
		{
			uiWrong++;
			if (psWrong == NULL)
			{
				psWrong = &psPins[i];
				szText.Append("its symbol calls the pin ");
				szText.Append(psWrong->pcPin->GetName());
				szText.Append(", and the ");
				szText.Append(psDatasheet->szPart);
				szText.Append("'s datasheet ");
				szNames.Remove(strcspn(szNames.Text(), "|"), szNames.Length());
				szText.Append(&szNames);
			}
		}
		szNames.Kill();
	}
	if (psWrong != NULL)
	{
		if (uiWrong > 1)
		{
			szText.Append(", one of ");
			szText.Append(uiWrong);
			szText.Append(" pins that differ");
		}
		mpcFaults->Add(KSF_WrongPinout, mpcDesign, psWrong, szText.Text());
	}
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a symbol with no pinout to check it against could have been checked:
// a chip's, or a maker's part whose pins have names.  KiCad's own connectors
// and boards haven't a datasheet.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemPinoutCheck::IsNeeded(SKicadSchemDesignPin* psPins, size uiNumPins)
{
	static const char*	aszNoMakers[] = { "Connector:", "Connector_Generic:", "Device:", "HCP65:" };
	const char*			szName;
	size				i;

	if (psPins->ePart == KSP_Chip)
	{
		return true;
	}
	for (i = 0; i < sizeof(aszNoMakers) / sizeof(const char*); i++)
	{
		if ((psPins->ePart != KSP_Outside) || StringStartsWith(psPins->pcSymbol->GetLibId(), aszNoMakers[i]))
		{
			return false;
		}
	}
	for (i = 0; i < uiNumPins; i++)
	{
		szName = psPins[i].pcPin->GetName();
		//noinspection HelperBypassed: IsSamePath compares paths; these are a pin's name and number.
		if (!StrEmpty(szName) && (StringCompare(szName, "~") != 0) && (StringCompare(szName, psPins[i].pcPin->GetNumber()) != 0))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the symbol's name for the pin is one of the datasheet's, szNames.  A
// supply's may be any supply's, and a ground's any ground's.  Its bar is only
// looked at if the part has two pins that differ by it.  A connector's
// datasheet may only number a pin, and the symbol may then call it anything.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemPinoutCheck::IsPinRight(const SPartDatasheet* psDatasheet, SKicadSchemDesignPin* psPin, const char* szNames)
{
	CArrayChars	aszNames;
	CChars		szText;
	CChars		szBarred;
	CChars		szPlain;
	CChars		szPlainName;
	const char*	szPinName;
	const char*	szName;
	bool		bRight;
	bool		bBar;
	size		i;

	szPinName = psPin->pcPin->GetName();
	bBar = strchr(szPinName, '~') != NULL;
	GetKicadSchemPlainPinName(szPinName, &szPlain);
	szText.Init(szNames);
	aszNames.Init();
	szText.Split(&aszNames, '|');
	bRight = false;
	for (i = 0; i < aszNames.NumElements(); i++)
	{
		szName = aszNames.GetText(i);
		GetKicadSchemPlainPinName(szName, &szPlainName);
		szBarred.Init("~");
		szBarred.Append(szName);
		if (szPlain.Equals(szPlainName))
		{
			bRight |= (szName[0] == '~') ? bBar : (!bBar || !psDatasheet->HasPin(szBarred.Text()));
		}
		else if (IsKicadSchemNoConnectName(szName))
		{
			bRight |= IsKicadSchemNoConnectName(szPinName);
		}
		//noinspection HelperBypassed: IsSamePath compares paths; these are a pin's name and number.
		else if (StringCompare(szName, psPin->pcPin->GetNumber()) == 0)
		{
			bRight = true;
		}
		else if (IsKicadSchemPowerNetName(szName) && IsKicadSchemPowerNetName(szPinName) && !IsKicadSchemNoConnectName(szPinName))
		{
			bRight |= IsKicadSchemGroundName(szName) == IsKicadSchemGroundName(szPinName);
		}
		szBarred.Kill();
		szPlainName.Kill();
	}
	aszNames.Kill();
	szText.Kill();
	szPlain.Kill();
	return bRight;
}

