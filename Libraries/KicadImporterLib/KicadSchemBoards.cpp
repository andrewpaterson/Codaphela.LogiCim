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
#include <stdlib.h>
#include "BaseLib/Atomic.h"
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/ArrayInt.h"
#include "BaseLib/Jobs.h"
#include "KicadLib/KicadSchemFile.h"
#include "KicadLib/KicadSchemNetlist.h"
#include "KicadLib/KicadSchemSheetUse.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadSchemLogicimConverter.h"
#include "KicadSchemBoards.h"
#include "KicadSchemBoardFiles.h"


struct SKicadSchemBoardConversion
{
	CKicadSchemFile					cFile;
	CKicadSchemNetlist				cNetlist;
	CKicadSchemLogicimConverter		cConverter;
	CKicadSchemBoardImporter*		pcImporter;  //Told when the circuit has been laid out.

	void	Kill(void);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemBoardConversion::Kill(void)
{
	cConverter.Kill();
	cNetlist.Kill();
	cFile.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the text is a whole number, as a pin's number mostly is, and
// the number.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemPinNumber(const char* szNumber, int32* piNumber)
{
	const char*	sz;
	int32		iNumber;

	if (StrEmpty(szNumber))
	{
		return false;
	}
	iNumber = 0;
	for (sz = szNumber; *sz != '\0'; sz++)
	{
		if ((*sz < '0') || (*sz > '9') || (iNumber > 100000))
		{
			return false;
		}
		iNumber = iNumber * 10 + (int32)(*sz - '0');
	}
	*piNumber = iNumber;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// uiNumPins is how many pins the connector has, on a net or not.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardConnector::Init(const char* szReference, size uiNumPins)
{
	CCircuitConnector::Init(szReference, uiNumPins);
	mcPins.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardConnector::Kill(void)
{
	mcPins.Kill();
	CCircuitConnector::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The connector's pin szNumber became the circuit pin, unless it already
// has one.  A pin with no number can't be found, so isn't kept.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardConnector::AddPin(const char* szNumber, CPinView* pcPin)
{
	if ((szNumber != NULL) && (mcPins.Get(szNumber) == NULL))
	{
		mcPins.Put(szNumber, &pcPin);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// NULL if the connector's pin has no circuit pin, as for no number: a pin of
// a KiCad symbol needn't have one.
//
//////////////////////////////////////////////////////////////////////////
CPinView* CKicadSchemBoardConnector::GetPin(const char* szNumber)
{
	CPinView**	ppcPin;

	ppcPin = (szNumber != NULL) ? mcPins.Get(szNumber) : NULL;
	return (ppcPin != NULL) ? *ppcPin : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoard::Init(const char* szSchematic)
{
	mszSchematic.Init(szSchematic);
	mpcCircuit = NULL;
	mpsConversion = NULL;
	mapcConnectors.Init();
	mbConverting = false;
	mbSheet = false;
	mpcSheetUse = NULL;
	mbLaidOut = false;
	mbPlaced = false;
	mbConverted = false;
	mpsFile = NULL;
	meFault = KSBF_NoFile;
	msCounts.Init();
	meNumbering = KSBN_None;
	muiNumbered = 0;
	mszNumbered.Init();
	mapcNumbered.Init();
	maszNumbered.Init();
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit belongs to the circuits it was made in.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoard::Kill(void)
{
	size						i;
	CKicadSchemBoardConnector*	pcConnector;

	maszNumbered.Kill();
	mapcNumbered.Kill();
	mszNumbered.Kill();
	for (i = 0; i < mapcConnectors.NumElements(); i++)
	{
		pcConnector = mapcConnectors.GetPtr(i);
		SafeKill(pcConnector);
	}
	mapcConnectors.Kill();
	mpcCircuit = NULL;
	mszSchematic.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* CKicadSchemBoard::AddConnector(const char* szReference, size uiNumPins)
{
	CKicadSchemBoardConnector*	pcConnector;

	pcConnector = NewMalloc<CKicadSchemBoardConnector>();
	pcConnector->Init(szReference, uiNumPins);
	mapcConnectors.Add(pcConnector);
	return pcConnector;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector a symbol of the board with uiNumSymbolPins pins stands
// for: the first with as many pins.  NULL if none has.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* CKicadSchemBoard::FindConnector(size uiNumSymbolPins)
{
	size						i;
	CKicadSchemBoardConnector*	pcConnector;

	for (i = 0; i < mapcConnectors.NumElements(); i++)
	{
		pcConnector = mapcConnectors.GetPtr(i);
		if (pcConnector->NumPins() == uiNumSymbolPins)
		{
			return pcConnector;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector with the reference, which is the first uiLength
// characters of szReference.  NULL if the board has none.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* CKicadSchemBoard::FindConnector(const char* szReference, size uiLength)
{
	size						i;
	CKicadSchemBoardConnector*	pcConnector;

	for (i = 0; i < mapcConnectors.NumElements(); i++)
	{
		pcConnector = mapcConnectors.GetPtr(i);
		if ((strlen(pcConnector->GetReference()) == uiLength) && (memcmp(pcConnector->GetReference(), szReference, uiLength) == 0))
		{
			return pcConnector;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Numbers the board's pins for a symbol with uiNumSymbolPins pins and the
// Pinout field szPinout, NULL or empty if it has none (see the class),
// unless they already are for those.  False if they can't be numbered: a
// field that doesn't fit the board isn't made up for by the connectors.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoard::NumberPins(size uiNumSymbolPins, const char* szPinout)
{
	CKicadSchemBoardConnector*	pcConnector;

	if (szPinout == NULL)
	{
		szPinout = "";
	}
	if ((meNumbering != KSBN_None) && (muiNumbered == uiNumSymbolPins) && mszNumbered.Equals(szPinout))
	{
		return true;
	}
	meNumbering = KSBN_None;
	muiNumbered = uiNumSymbolPins;
	mszNumbered.Set(szPinout);
	mapcNumbered.ReInit();
	maszNumbered.ReInit();
	if (uiNumSymbolPins == 0)
	{
		return false;
	}

	if (!mszNumbered.Empty())
	{
		if (NumberField(uiNumSymbolPins, mszNumbered.Text()))
		{
			meNumbering = KSBN_Field;
			return true;
		}
	}
	else
	{
		pcConnector = FindConnector(uiNumSymbolPins);
		if (pcConnector != NULL)
		{
			mapcNumbered.Add(pcConnector);
			meNumbering = KSBN_Connector;
			return true;
		}
		if (NumberDip(uiNumSymbolPins))
		{
			meNumbering = KSBN_Dip;
			return true;
		}
	}
	mapcNumbered.ReInit();
	maszNumbered.ReInit();
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector's pin iNumber as the symbol's next pin.  False if the
// connector has no such pin or it's some pin of the symbol's already.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoard::AddNumbered(CKicadSchemBoardConnector* pcConnector, int32 iNumber)
{
	CChars	szNumber;
	size	i;
	bool	bResult;

	szNumber.Init();
	szNumber.Append(iNumber);
	bResult = pcConnector->HasPlace(szNumber.Text());
	for (i = 0; bResult && (i < mapcNumbered.NumElements()); i++)
	{
		bResult = (mapcNumbered.GetPtr(i) != pcConnector) || (StringCompare(maszNumbered.GetText(i), szNumber.Text()) != 0);
	}
	if (bResult)
	{
		mapcNumbered.Add(pcConnector);
		maszNumbered.Add(szNumber.Text());
	}
	szNumber.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector pins a Pinout field gives, in its order: runs with commas
// between them, each a connector's reference and its pin, or its first
// and last pins with a dash between, counting up or down ("J2 1-9, J1 9-1,
// J4 1").  False unless every run reads, names a connector of the board
// and pins it has, no pin is given twice and there are uiNumSymbolPins.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoard::NumberField(size uiNumSymbolPins, const char* szPinout)
{
	const char*					sz;
	const char*					szReference;
	CKicadSchemBoardConnector*	pcConnector;
	int32						aiPins[2];
	int32						iPin;
	size						uiPins;
	size						uiDigits;

	sz = szPinout;
	for (;;)
	{
		while (*sz == ' ')
		{
			sz++;
		}
		szReference = sz;
		while ((*sz != '\0') && (*sz != ' ') && (*sz != ',') && (*sz != '-'))
		{
			sz++;
		}
		pcConnector = FindConnector(szReference, (size)(sz - szReference));
		if ((pcConnector == NULL) || (*sz != ' '))
		{
			return false;
		}

		for (uiPins = 0; uiPins < 2; uiPins++)
		{
			while (*sz == ' ')
			{
				sz++;
			}
			iPin = 0;
			for (uiDigits = 0; (*sz >= '0') && (*sz <= '9'); uiDigits++)
			{
				iPin = iPin * 10 + (int32)(*sz - '0');
				sz++;
			}
			if ((uiDigits == 0) || (uiDigits > 6))
			{
				return false;
			}
			aiPins[uiPins] = iPin;
			while (*sz == ' ')
			{
				sz++;
			}
			if ((uiPins == 1) || (*sz != '-'))
			{
				break;
			}
			sz++;
		}
		if (uiPins == 0)
		{
			aiPins[1] = aiPins[0];
		}

		for (iPin = aiPins[0]; ; iPin += (aiPins[1] > aiPins[0]) ? 1 : -1)
		{
			if ((mapcNumbered.NumElements() == uiNumSymbolPins) || !AddNumbered(pcConnector, iPin))
			{
				return false;
			}
			if (iPin == aiPins[1])
			{
				break;
			}
		}

		if (*sz == '\0')
		{
			return mapcNumbered.NumElements() == uiNumSymbolPins;
		}
		if (*sz != ',')
		{
			return false;
		}
		sz++;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pins of the connectors whose pins add up to uiNumSymbolPins, in a
// DIP's order by where they're drawn: down the left column from the top,
// then up the right.  False unless one set of two or more connectors with
// pins adds up, every pin of theirs has a place, the places are in two
// columns and no two are the same.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoard::NumberDip(size uiNumSymbolPins)
{
	CArrayTemplatePtr<CKicadSchemBoardConnector>	apcConnectors;
	CKicadSchemBoardConnector*						pcConnector;
	size											i;
	size											j;
	size											uiSet;
	size											uiSets;
	size											uiFound;
	size											uiTotal;
	size											uiMembers;
	size											uiBest;
	float64											fLeft;
	float64											fRight;
	float64											fBest;
	SFloat64Vec2*									psPlace;
	bool											bLeft;
	bool											bResult;
	CArrayTemplatePtr<CKicadSchemBoardConnector>	apcPinConnectors;
	CArrayInt										aiPinPlaces;
	CArrayInt										aiTaken;

	apcConnectors.Init();
	for (i = 0; i < mapcConnectors.NumElements(); i++)
	{
		pcConnector = mapcConnectors.GetPtr(i);
		if ((pcConnector->NumPins() > 0) && (pcConnector->NumPlaces() == pcConnector->NumPins()))
		{
			apcConnectors.Add(pcConnector);
		}
	}
	if ((apcConnectors.NumElements() < 2) || (apcConnectors.NumElements() > KICAD_SCHEM_BOARD_MAX_DIP_CONNECTORS))
	{
		apcConnectors.Kill();
		return false;
	}

	//The one set of them that adds up.
	uiSets = (size)1 << apcConnectors.NumElements();
	uiFound = 0;
	uiBest = 0;
	for (uiSet = 1; uiSet < uiSets; uiSet++)
	{
		uiTotal = 0;
		uiMembers = 0;
		for (i = 0; i < apcConnectors.NumElements(); i++)
		{
			if (uiSet & ((size)1 << i))
			{
				uiTotal += apcConnectors.GetPtr(i)->NumPins();
				uiMembers++;
			}
		}
		if ((uiTotal == uiNumSymbolPins) && (uiMembers >= 2))
		{
			uiFound++;
			uiBest = uiSet;
		}
	}
	if (uiFound != 1)
	{
		apcConnectors.Kill();
		return false;
	}

	//Its pins, and the two columns they're in.
	apcPinConnectors.Init();
	aiPinPlaces.Init();
	fLeft = 0;
	fRight = 0;
	for (i = 0; i < apcConnectors.NumElements(); i++)
	{
		if (!(uiBest & ((size)1 << i)))
		{
			continue;
		}
		pcConnector = apcConnectors.GetPtr(i);
		for (j = 0; j < pcConnector->NumPlaces(); j++)
		{
			psPlace = pcConnector->GetPlace(j);
			if ((apcPinConnectors.NumElements() == 0) || (psPlace->x < fLeft))
			{
				fLeft = psPlace->x;
			}
			if ((apcPinConnectors.NumElements() == 0) || (psPlace->x > fRight))
			{
				fRight = psPlace->x;
			}
			apcPinConnectors.Add(pcConnector);
			aiPinPlaces.Add((int)j);
		}
	}
	apcConnectors.Kill();

	bResult = (fRight - fLeft) > KICAD_SCHEM_BOARD_PLACE_TOLERANCE;
	for (i = 0; bResult && (i < apcPinConnectors.NumElements()); i++)
	{
		psPlace = apcPinConnectors.GetPtr(i)->GetPlace((size)aiPinPlaces.GetValue(i));
		bResult = ((psPlace->x - fLeft) < KICAD_SCHEM_BOARD_PLACE_TOLERANCE) || ((fRight - psPlace->x) < KICAD_SCHEM_BOARD_PLACE_TOLERANCE);
	}

	//Down the left column, then up the right: each time the pin not yet taken that's next.
	aiTaken.Init();
	for (i = 0; bResult && (i < apcPinConnectors.NumElements()); i++)
	{
		aiTaken.Add(0);
	}
	for (bLeft = true; bResult; bLeft = false)
	{
		for (;;)
		{
			uiBest = ARRAY_ELEMENT_NOT_FOUND;
			fBest = 0;
			for (i = 0; i < apcPinConnectors.NumElements(); i++)
			{
				psPlace = apcPinConnectors.GetPtr(i)->GetPlace((size)aiPinPlaces.GetValue(i));
				if ((aiTaken.GetValue(i) != 0) || (((psPlace->x - fLeft) < KICAD_SCHEM_BOARD_PLACE_TOLERANCE) != bLeft))
				{
					continue;
				}
				if ((uiBest == ARRAY_ELEMENT_NOT_FOUND) || (bLeft ? (psPlace->y < fBest) : (psPlace->y > fBest)))
				{
					uiBest = i;
					fBest = psPlace->y;
				}
				else if (((psPlace->y - fBest) < KICAD_SCHEM_BOARD_PLACE_TOLERANCE) && ((fBest - psPlace->y) < KICAD_SCHEM_BOARD_PLACE_TOLERANCE))
				{
					bResult = false;
				}
			}
			if ((uiBest == ARRAY_ELEMENT_NOT_FOUND) || !bResult)
			{
				break;
			}
			aiTaken.SetValue(uiBest, 1);
			mapcNumbered.Add(apcPinConnectors.GetPtr(uiBest));
			maszNumbered.Add(apcPinConnectors.GetPtr(uiBest)->GetPlaceNumber((size)aiPinPlaces.GetValue(uiBest)));
		}
		if (!bLeft)
		{
			break;
		}
	}
	aiTaken.Kill();
	aiPinPlaces.Kill();
	apcPinConnectors.Kill();
	return bResult && (mapcNumbered.NumElements() == uiNumSymbolPins);
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit pin of the connector pin that the symbol's pin with the
// number stands for, as the board's pins were numbered (NumberPins).
// NULL if they weren't, if the symbol's pin isn't one of them, or if the
// connector's pin has no circuit pin (it's on a supply, or on nothing).
//
//////////////////////////////////////////////////////////////////////////
CPinView* CKicadSchemBoard::GetSymbolPin(const char* szSymbolPinNumber)
{
	CKicadSchemBoardConnector*	pcConnector;
	const char*					szNumber;

	pcConnector = GetSymbolConnector(szSymbolPinNumber, &szNumber);
	return (pcConnector != NULL) ? pcConnector->GetPin(szNumber) : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The connector that the symbol's pin with the number is a pin of, and in
// pszNumber its number there, as the board's pins were numbered.  NULL if
// they weren't, or if the symbol's pin isn't one of them.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* CKicadSchemBoard::GetSymbolConnector(const char* szSymbolPinNumber, const char** pszNumber)
{
	int32	iNumber;

	if (meNumbering == KSBN_Connector)
	{
		*pszNumber = szSymbolPinNumber;
		return mapcNumbered.GetPtr(0);
	}

	//The symbol's pins are numbered from 1.
	if ((meNumbering == KSBN_None) || !GetKicadSchemPinNumber(szSymbolPinNumber, &iNumber) || (iNumber < 1) || ((size)iNumber > mapcNumbered.NumElements()))
	{
		return NULL;
	}
	*pszNumber = maszNumbered.GetText((size)iNumber - 1);
	return mapcNumbered.GetPtr((size)iNumber - 1);
}


//////////////////////////////////////////////////////////////////////////
//
// How the board's pins are numbered, appended to pszPinout: the connector
// pins in the order of the symbol's pins, each run of a connector's pins
// that count up or down by one as its first and last, "J2 1-20, J3 20-1".
// A connector that is the symbol is its name alone, "J1".  Nothing if
// they aren't numbered.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoard::GetPinout(CChars* pszPinout)
{
	size						i;
	size						uiStart;
	CKicadSchemBoardConnector*	pcConnector;
	int32						iNumber;
	int32						iNext;
	int32						iStep;
	bool						bNumber;
	bool						bNext;

	if (meNumbering == KSBN_Connector)
	{
		pszPinout->Append(mapcNumbered.GetPtr(0)->GetReference());
		return;
	}
	if (meNumbering == KSBN_None)
	{
		return;
	}

	i = 0;
	while (i < mapcNumbered.NumElements())
	{
		uiStart = i;
		pcConnector = mapcNumbered.GetPtr(i);
		bNumber = GetKicadSchemPinNumber(maszNumbered.GetText(i), &iNumber);
		iStep = 0;
		i++;
		while (bNumber && (i < mapcNumbered.NumElements()) && (mapcNumbered.GetPtr(i) == pcConnector))
		{
			bNext = GetKicadSchemPinNumber(maszNumbered.GetText(i), &iNext);
			if (!bNext || ((iNext != iNumber + 1) && (iNext != iNumber - 1)) || ((iStep != 0) && (iNext - iNumber != iStep)))
			{
				break;
			}
			iStep = iNext - iNumber;
			iNumber = iNext;
			i++;
		}
		if (uiStart > 0)
		{
			pszPinout->Append(", ");
		}
		pszPinout->Append(pcConnector->GetReference());
		pszPinout->Append(' ');
		pszPinout->Append(maszNumbered.GetText(uiStart));
		if (i - 1 > uiStart)
		{
			pszPinout->Append('-');
			pszPinout->Append(maszNumbered.GetText(i - 1));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The board's connectors that have pins and how many each has, appended
// to pszText: "J1 24, J3 4".
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoard::GetConnectorsText(CChars* pszText)
{
	size						i;
	CKicadSchemBoardConnector*	pcConnector;
	bool						bFirst;

	bFirst = true;
	for (i = 0; i < mapcConnectors.NumElements(); i++)
	{
		pcConnector = mapcConnectors.GetPtr(i);
		if (pcConnector->NumPins() > 0)
		{
			if (!bFirst)
			{
				pszText->Append(", ");
			}
			pszText->Append(pcConnector->GetReference());
			pszText->Append(' ');
			pszText->Append(pcConnector->NumPins());
			bFirst = false;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoard::SetCounts(SKicadSchemLogicimCounts* psCounts)
{
	msCounts = *psCounts;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemBoard::NumConnectors(void) const { return mapcConnectors.NumElements(); }
void CKicadSchemBoard::SetCircuit(CCircuitView* pcCircuit) { mpcCircuit = pcCircuit; }
void CKicadSchemBoard::SetConversion(SKicadSchemBoardConversion* psConversion) { mpsConversion = psConversion; }
SKicadSchemBoardConversion* CKicadSchemBoard::GetConversion(void) const { return mpsConversion; }
void CKicadSchemBoard::SetConverting(bool bConverting) { mbConverting = bConverting; }
void CKicadSchemBoard::SetSheetUse(CKicadSchemSheetUse* pcSheetUse) { mpcSheetUse = pcSheetUse; }
void CKicadSchemBoard::SetSheet(void) { mbSheet = true; }
void CKicadSchemBoard::SetLaidOut(void) { mbLaidOut = true; mbPlaced = true; }
void CKicadSchemBoard::SetKeepsPins(void) { mbLaidOut = true; }
void CKicadSchemBoard::SetConverted(void) { mbConverted = true; }
void CKicadSchemBoard::SetFile(SProjectFile* psFile) { mpsFile = psFile; }
void CKicadSchemBoard::SetFault(EKicadSchemBoardFault eFault) { meFault = eFault; }
const char* CKicadSchemBoard::GetSchematic(void) const { return mszSchematic.Text(); }
CCircuitView* CKicadSchemBoard::GetCircuit(void) const { return mpcCircuit; }
bool CKicadSchemBoard::IsConverting(void) const { return mbConverting; }
bool CKicadSchemBoard::IsSheet(void) const { return mbSheet; }
CKicadSchemSheetUse* CKicadSchemBoard::GetSheetUse(void) const { return mpcSheetUse; }
bool CKicadSchemBoard::IsLaidOut(void) const { return mbLaidOut; }
bool CKicadSchemBoard::IsPlaced(void) const { return mbPlaced; }
bool CKicadSchemBoard::IsConverted(void) const { return mbConverted; }
SProjectFile* CKicadSchemBoard::GetFile(void) const { return mpsFile; }
EKicadSchemBoardFault CKicadSchemBoard::GetFault(void) const { return meFault; }
CKicadSchemBoardConnector* CKicadSchemBoard::GetConnector(size uiIndex) { return mapcConnectors.SafeGetPtr(uiIndex); }
EKicadSchemBoardNumbering CKicadSchemBoard::GetNumbering(void) const { return meNumbering; }
SKicadSchemLogicimCounts* CKicadSchemBoard::GetCounts(void) { return &msCounts; }


//////////////////////////////////////////////////////////////////////////
//
// The circuits and fonts must outlive the importer, and the variables
// its imports.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::Init(CCircuitViews* pcCircuits, CCircuitFonts* pcFonts, CKicadPathVariables* pcVariables)
{
	mpcCircuits = pcCircuits;
	mpcFonts = pcFonts;
	mpcVariables = pcVariables;
	mpcLibraries = NULL;
	mpcFamilies = NULL;
	mapcBoards.Init();
	maiFaults.Init();
	maszFaults.Init();
	mpcProgress = NULL;
	mpcJobs = NULL;
	mpcTop = NULL;
	miLayingOut = 0;
	mbFiles = false;
	maszSchematics.Init();
	maszFiles.Init();
	mszProjectFile.Init();
	miStop = 0;
}


//////////////////////////////////////////////////////////////////////////
//
// pcProgress is told each board's steps as it's made (see
// CKicadSchemImportProgress), NULL for none.  It isn't held.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::SetProgress(CKicadSchemImportProgress* pcProgress)
{
	mpcProgress = pcProgress;
}


//////////////////////////////////////////////////////////////////////////
//
// With pcJobs each board's circuit is laid out as a job of theirs (see the
// class); with NULL, on the thread that calls Begin.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::SetJobs(CJobs* pcJobs)
{
	mpcJobs = pcJobs;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::SetFamilies(CFamilyVoltageConfigurationStore* pcFamilies)
{
	mpcFamilies = pcFamilies;
}


//////////////////////////////////////////////////////////////////////////
//
// With pcLibraries a symbol's fields are looked for in its own library
// too (see GetLibrarySymbol); with NULL, in its schematic alone.  The
// libraries are read as the boards' circuits are built, on the thread
// that calls Begin.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::SetLibraries(CKicadSymbolLibraries* pcLibraries)
{
	mpcLibraries = pcLibraries;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemLibSymbol* CKicadSchemBoardImporter::GetLibrarySymbol(const char* szLibraryId, const char* szDrawnIn, const char** pszNotFound)
{
	CKicadSchemLibSymbol*		pcSymbol;
	EKicadSymbolLibraryFound	eFound;
	const char*					szNotFound;

	pcSymbol = NULL;
	szNotFound = NULL;
	if (mpcLibraries != NULL)
	{
		pcSymbol = mpcLibraries->GetSymbol(szLibraryId, szDrawnIn, &eFound);
		switch (eFound)
		{
		case KSLF_NotInTable:
			szNotFound = "its library isn't in a symbol library table";
			break;
		case KSLF_PathNotSet:
			szNotFound = "its library's path has a variable that isn't set";
			break;
		case KSLF_NoFile:
			szNotFound = "its library's file isn't there";
			break;
		case KSLF_NotRead:
			szNotFound = "its library couldn't be read";
			break;
		case KSLF_NoSymbol:
			szNotFound = "its library hasn't the symbol";
			break;
		default:
			break;
		}
	}
	if (pszNotFound != NULL)
	{
		*pszNotFound = szNotFound;
	}
	return pcSymbol;
}


//////////////////////////////////////////////////////////////////////////
//
// Kept as "B3 (HCP65:Audio_DAC) on Audio Board: what didn't fit", once
// for all the units of a chip.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::AddFault(EKicadSchemBoardFault eFault, const char* szDrawnIn, const char* szReference, const char* szLibraryId, const char* szDetail)
{
	CChars	szText;
	CChars	szName;
	size	i;

	szText.Init(szReference);
	szText.Append(" (");
	szText.Append(szLibraryId);
	szText.Append(") on ");
	GetKicadSchemBoardName(szDrawnIn, &szName);
	szText.Append(szName.Text());
	szName.Kill();
	if (!StrEmpty(szDetail))
	{
		szText.Append(": ");
		szText.Append(szDetail);
	}
	for (i = 0; i < maiFaults.NumElements(); i++)
	{
		if ((maiFaults.GetValue(i) == (int)eFault) && szText.Equals(maszFaults.GetText(i)))
		{
			szText.Kill();
			return;
		}
	}
	maiFaults.Add((int)eFault);
	maszFaults.Add(szText.Text());
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What the import couldn't make whole, as text for whoever imported:
// appended to pszText, for each kind of fault there is a line saying what
// and how many, then the first uiMostOfEach of them a line each (see
// AddFault) and a line for how many more.  Nothing if there's no fault.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::GetFaultsText(CChars* pszText, size uiMostOfEach)
{
	static const char*	aszKinds[KSBF_Count] =
	{
		"Board symbols that name no schematic, left as placeholders",
		"Board symbols whose library wasn't found, left as placeholders",
		"Boards whose schematic isn't there or couldn't be read, left as placeholders",
		"Boards drawn on themselves, left as placeholders",
		"Boards whose LogiCim file can't be read or wasn't converted from KiCad, left as placeholders",
		"Boards with no connector, left as placeholders",
		"Boards whose connectors don't fit their symbol's pins, drawn with no pin joined",
		"Boards whose Pinout field doesn't fit their connectors, drawn with no pin joined",
		"Chips of a logic family with no timings, given LVC's",
		"Memories and programmable logic with no contents' file, a flash's bytes all $FF",
		"Sheets whose schematic isn't there, couldn't be read or is drawn on itself, left out",
		"Sheets' pins that are buses, or have no label of their name in the sheet, joined to nothing",
	};
	int			iFault;
	size		i;
	CArrayChars	aszFaults;

	for (iFault = 0; iFault < KSBF_Count; iFault++)
	{
		aszFaults.Init();
		for (i = 0; i < maiFaults.NumElements(); i++)
		{
			if (maiFaults.GetValue(i) == iFault)
			{
				aszFaults.Add(maszFaults.GetText(i));
			}
		}
		AppendKicadSchemList(pszText, aszKinds[iFault], &aszFaults, uiMostOfEach);
		aszFaults.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemBoardImporter::NumFaults(EKicadSchemBoardFault eFault)
{
	size	i;
	size	uiCount;

	uiCount = 0;
	for (i = 0; i < maiFaults.NumElements(); i++)
	{
		if (maiFaults.GetValue(i) == (int)eFault)
		{
			uiCount++;
		}
	}
	return uiCount;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuits keep what was made.  An import begun is ended first.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::Kill(void)
{
	size				i;
	CKicadSchemBoard*	pcBoard;

	End();
	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		pcBoard = mapcBoards.GetPtr(i);
		SafeKill(pcBoard);
	}
	mapcBoards.Kill();
	mszProjectFile.Kill();
	maszFiles.Kill();
	maszSchematics.Kill();
	maszFaults.Kill();
	maiFaults.Kill();
	mpcLibraries = NULL;
	mpcVariables = NULL;
	mpcFonts = NULL;
	mpcCircuits = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The board's circuit, made from its schematic with the boards it draws.
// NULL if it, or a board it draws, can't be made.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CKicadSchemBoardImporter::Import(const char* szSchematic)
{
	Begin(szSchematic);
	return End();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void KicadSchemBoardLayOutJob(void* pvConversion)
{
	SKicadSchemBoardConversion*	psConversion;

	psConversion = (SKicadSchemBoardConversion*)pvConversion;
	psConversion->cConverter.LayOut();
	psConversion->pcImporter->LaidOut();
}


//////////////////////////////////////////////////////////////////////////
//
// Builds the board's circuit, in the project's own file, and those of the
// boards it draws, and has every circuit built laid out: by the jobs, or
// with none here and now.  False if it, or a board it draws, can't be made;
// the circuits that were built are laid out all the same.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::Begin(const char* szSchematic)
{
	CChars	szFullPath;

	maszSchematics.ReInit();
	maszFiles.ReInit();
	mszProjectFile.Clear();
	if (ResolvePath(szSchematic, NULL, &szFullPath))
	{
		maszSchematics.Add(szFullPath.Text());
		maszFiles.Add("");
		if (mbFiles)
		{
			GetKicadSchemBoardFile(szFullPath.Text(), &mszProjectFile);
		}
		szFullPath.Kill();
	}
	return BuildAndLayOut();
}


//////////////////////////////////////////////////////////////////////////
//
// Converts each schematic, by its full path, to the file of the same index,
// empty for the project's own, as Begin does the one.  A file that's there
// is converted again.  False if none can be.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::Begin(CArrayChars* paszSchematics, CArrayChars* paszFiles)
{
	maszSchematics.ReInit();
	maszFiles.ReInit();
	mszProjectFile.Clear();
	maszSchematics.Copy(paszSchematics);
	maszFiles.Copy(paszFiles);
	return BuildAndLayOut();
}


//////////////////////////////////////////////////////////////////////////
//
// The boards of maszSchematics, for Begin.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::BuildAndLayOut(void)
{
	CSerialJobs					cSerialJobs;
	CJobs*						pcJobs;
	SKicadSchemBoardConversion*	psConversion;
	size						i;
	EKicadSchemBoardFault		eFault;
	CKicadSchemBoard*			pcBoard;

	mpcTop = NULL;
	for (i = 0; i < maszSchematics.NumElements(); i++)
	{
		pcBoard = GetBoard(maszSchematics.GetText(i), NULL, &eFault);
		mpcTop = (mpcTop == NULL) ? pcBoard : mpcTop;
	}

	//Counted before any is given, so that the count isn't seen at nothing while there are more to give.
	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		if (mapcBoards.GetPtr(i)->GetConversion() != NULL)
		{
			AtomicAdd(&miLayingOut, 1);
		}
	}
	pcJobs = (mpcJobs != NULL) ? mpcJobs : &cSerialJobs;
	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		psConversion = mapcBoards.GetPtr(i)->GetConversion();
		if (psConversion != NULL)
		{
			pcJobs->Run(KicadSchemBoardLayOutJob, psConversion);
		}
	}
	return mpcTop != NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::LaidOut(void)
{
	AtomicAdd(&miLayingOut, -1);
}


//////////////////////////////////////////////////////////////////////////
//
// Every circuit given to be laid out has been.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::IsDone(void)
{
	return AtomicLoad(&miLayingOut) == 0;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuits being laid out, and those still waiting to be, stop at
// their next step: IsDone is true soon, though not yet, and End won't wait
// long.  Any thread may call it, one telling the progress too.  The
// importer stays cancelled.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::Cancel(void)
{
	AtomicStore(&miStop, 1);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::IsCancelled(void)
{
	return AtomicLoad(&miStop) != 0;
}


//////////////////////////////////////////////////////////////////////////
//
// Waits for the circuits to be laid out, and gives the circuit of the
// board the import began with: NULL if it couldn't be made, if the import
// was cancelled, or if none was begun.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CKicadSchemBoardImporter::End(void)
{
	size						i;
	CKicadSchemBoard*			pcBoard;
	SKicadSchemBoardConversion*	psConversion;
	CCircuitView*				pcCircuit;

	if ((mpcJobs != NULL) && !IsDone())
	{
		mpcJobs->Wait();
	}
	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		pcBoard = mapcBoards.GetPtr(i);
		psConversion = pcBoard->GetConversion();
		if (psConversion != NULL)
		{
			pcBoard->SetCounts(psConversion->cConverter.GetCounts());
			pcBoard->SetConversion(NULL);
			psConversion->Kill();
			free(psConversion);
		}
	}

	pcCircuit = NULL;
	if ((mpcTop != NULL) && !IsCancelled())
	{
		if (mbFiles)
		{
			FinishFiles();
		}
		pcCircuit = mpcTop->GetCircuit();
	}
	mpcTop = NULL;
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemBoardImporter::ResolvePath(const char* szPath, const char* szDrawnIn, CChars* pszFullPath)
{
	return mpcVariables->Resolve(szPath, szDrawnIn, pszFullPath);
}


//////////////////////////////////////////////////////////////////////////
//
// A board already made isn't made again, nor one that failed, unless its
// circuit went in the file of another board that drew it.  A sheet's circuit
// is its sheet's alone, even where its schematic is a board's too.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::GetBoard(const char* szSchematic, const char* szDrawnIn, EKicadSchemBoardFault* peFault)
{
	CChars				szFullPath;
	CChars				szFile;
	size				i;
	CKicadSchemBoard*	pcBoard;
	CFileUtil			cFileUtil;
	SProjectFile*		psInto;
	bool				bFile;
	bool				bConvert;

	*peFault = KSBF_NoFile;
	if (!ResolvePath(szSchematic, szDrawnIn, &szFullPath))
	{
		return NULL;
	}
	pcBoard = GetConverting();
	szFile.Init();
	bFile = GetFile(szFullPath.Text(), &szFile, &bConvert);
	psInto = ((pcBoard != NULL) && (pcBoard->GetFile() != NULL)) ? pcBoard->GetFile() : mpcCircuits->GetOwnFile();

	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		pcBoard = mapcBoards.GetPtr(i);
		if ((CompareFileNamesNTFS(pcBoard->GetSchematic(), szFullPath.Text()) == 0) &&
			(pcBoard->IsConverting() || (!pcBoard->IsSheet() && (bFile || (pcBoard->GetFile() == NULL) || (pcBoard->GetFile() == psInto)))))
		{
			szFile.Kill();
			szFullPath.Kill();
			if (pcBoard->IsConverting())
			{
				gcLogger.Error2(__METHOD__, " Board [", pcBoard->GetSchematic(), "] is drawn on itself.", NULL);
				*peFault = KSBF_OnItself;
				return NULL;
			}
			*peFault = pcBoard->GetFault();
			return (pcBoard->GetCircuit() != NULL) ? pcBoard : NULL;
		}
	}

	pcBoard = NULL;
	if (bFile && !bConvert && cFileUtil.Exists(szFile.Text()))
	{
		pcBoard = LoadBoard(szFullPath.Text(), szFile.Text(), psInto, peFault);
	}
	else if (cFileUtil.Exists(szFullPath.Text()))
	{
		if (bFile)
		{
			psInto = szFile.Empty() ? mpcCircuits->GetOwnFile() : mpcCircuits->AddNewFile(szFile.Text());
		}
		pcBoard = Convert(szFullPath.Text(), NULL, NULL, psInto);
		if ((pcBoard == NULL) && !szFile.Empty())
		{
			mpcCircuits->RemoveFile(psInto);
		}
	}
	else
	{
		gcLogger.Error2(__METHOD__, " Board schematic [", szFullPath.Text(), "] (", szSchematic, ") doesn't exist.", NULL);
	}
	szFile.Kill();
	szFullPath.Kill();
	return pcBoard;
}


//////////////////////////////////////////////////////////////////////////
//
// A sheet's file is relative to the schematic it's drawn in, and is made
// again for each sheet.  A sheet in itself, however far down, isn't made.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::GetSheet(CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcDrawnIn)
{
	CChars				szFullPath;
	size				i;
	CKicadSchemBoard*	pcBoard;
	CFileUtil			cFileUtil;
	bool				bMake;

	if (StrEmpty(pcSheet->GetSheetFile()) || !ResolvePath(pcSheet->GetSheetFile(), pcDrawnIn->GetSchematic(), &szFullPath))
	{
		return NULL;
	}
	bMake = cFileUtil.Exists(szFullPath.Text());
	for (i = 0; bMake && (i < mapcBoards.NumElements()); i++)
	{
		pcBoard = mapcBoards.GetPtr(i);
		bMake = !pcBoard->IsConverting() || (CompareFileNamesNTFS(pcBoard->GetSchematic(), szFullPath.Text()) != 0);
	}
	pcBoard = bMake ? Convert(szFullPath.Text(), pcSheet, pcDrawnIn, pcDrawnIn->GetFile()) : NULL;
	szFullPath.Kill();
	return pcBoard;
}


//////////////////////////////////////////////////////////////////////////
//
// Loads the schematic and builds its circuit, which builds those of the
// boards it draws first.  What it was built from is kept with the board
// until the circuit has been laid out (Begin and End).  pcSheet is the
// sheet it's made for, drawn on pcDrawnIn, both NULL for a board.  The
// circuit goes in psFile.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::Convert(const char* szFullPath, CKicadSchemSheet* pcSheet, CKicadSchemBoard* pcDrawnIn, SProjectFile* psFile)
{
	CKicadSchemBoard*				pcBoard;
	SKicadSchemBoardConversion*		psConversion;
	CKicadSchemSheetUse				cSheetUse;
	CChars							szTypeName;
	bool							bResult;

	pcBoard = NewMalloc<CKicadSchemBoard>();
	pcBoard->Init(szFullPath);
	mapcBoards.Add(pcBoard);
	pcBoard->SetConverting(true);
	pcBoard->SetConverted();
	pcBoard->SetFile(psFile);

	GetTypeName(szFullPath, (pcSheet != NULL) ? pcSheet->GetSheetName() : NULL, psFile, &szTypeName);
	if (mpcProgress != NULL)
	{
		mpcProgress->Progress(szTypeName.Text(), "Reading", KICAD_SCHEM_IMPORT_STEP_READ, KICAD_SCHEM_IMPORT_STEPS);
	}
	psConversion = NewMalloc<SKicadSchemBoardConversion>();
	psConversion->pcImporter = this;
	psConversion->cFile.Init();
	bResult = psConversion->cFile.Load((char*)szFullPath);
	if (pcSheet != NULL)
	{
		pcBoard->SetSheet();
		cSheetUse.Init(pcDrawnIn->GetSheetUse(), pcSheet);
		psConversion->cFile.UseSheet(&cSheetUse);
	}
	else
	{
		cSheetUse.Init(psConversion->cFile.GetUuid());
	}
	pcBoard->SetSheetUse(&cSheetUse);
	psConversion->cNetlist.Init(&psConversion->cFile);
	bResult = bResult && psConversion->cNetlist.Build();
	psConversion->cConverter.Init(&psConversion->cFile, &psConversion->cNetlist, mpcCircuits, mpcFonts);
	psConversion->cConverter.SetFamilies(mpcFamilies);
	psConversion->cConverter.SetBoards(pcBoard, this);
	psConversion->cConverter.SetProgress(mpcProgress);
	psConversion->cConverter.SetStop(&miStop);
	bResult = bResult && psConversion->cConverter.Build(szTypeName.Text());
	if (bResult)
	{
		pcBoard->SetCircuit(psConversion->cConverter.GetCircuit());
		pcBoard->SetConversion(psConversion);
	}
	else
	{
		gcLogger.Error2(__METHOD__, " Board schematic [", szFullPath, "] couldn't be imported.", NULL);
		psConversion->Kill();
		free(psConversion);
	}
	pcBoard->SetConverting(false);
	if (!bResult)
	{
		pcBoard->SetFile(NULL);
	}
	pcBoard->SetSheetUse(NULL);
	cSheetUse.Kill();

	szTypeName.Kill();
	return bResult ? pcBoard : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The sheet's name or, for a board (szSheetName is NULL) or a sheet with
// none, the schematic's file name without ".kicad_sch", with " 2", " 3"
// ... after it if another circuit of psFile already has the name.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemBoardImporter::GetTypeName(const char* szFullPath, const char* szSheetName, SProjectFile* psFile, CChars* pszTypeName)
{
	CChars		szName;
	int32		iCopy;

	if (StrEmpty(szSheetName))
	{
		GetKicadSchemBoardName(szFullPath, &szName);
	}
	else
	{
		szName.Init(szSheetName);
	}
	pszTypeName->Init(szName.Text());
	for (iCopy = 2; mpcCircuits->Get(psFile, pszTypeName->Text()) != NULL; iCopy++)
	{
		pszTypeName->Set(szName.Text());
		pszTypeName->Append(' ');
		pszTypeName->Append(iCopy);
	}
	szName.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoard* CKicadSchemBoardImporter::GetBoardForCircuit(CCircuitView* pcCircuit)
{
	size	i;

	for (i = 0; i < mapcBoards.NumElements(); i++)
	{
		if (mapcBoards.GetPtr(i)->GetCircuit() == pcCircuit)
		{
			return mapcBoards.GetPtr(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemBoardImporter::NumBoards(void) const { return mapcBoards.NumElements(); }
CKicadSchemBoard* CKicadSchemBoardImporter::GetBoard(size uiIndex) { return mapcBoards.SafeGetPtr(uiIndex); }
size CKicadSchemBoardImporter::NumFaults(void) const { return maiFaults.NumElements(); }
EKicadSchemBoardFault CKicadSchemBoardImporter::GetFault(size uiIndex) { return (EKicadSchemBoardFault)maiFaults.GetValue(uiIndex); }
const char* CKicadSchemBoardImporter::GetFaultText(size uiIndex) { return maszFaults.GetText(uiIndex); }
