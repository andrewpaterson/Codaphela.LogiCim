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
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/StringHelper.h"
#include "LogicimLib/ProjectFile.h"
#include "KicadSchemBoardFiles.h"
#include "KicadSchemDesign.h"
#include "KicadSchemFaults.h"


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
const char* GetKicadSchemFaultName(EKicadSchemFault eFault)
{
	static const char*	aszNames[KSF_Count] = { "No supply", "Wrong supply", "Supplies joined", "Two sources", "Not driven", "Outputs joined", "Output on a supply", "Signal on another pin", "Signal left open", "Ground left open", "Bits out of order", "Supply out of range", "High too low", "High too high", "Pull-up too low", "Wrong pinout", "Outputs fight", "Control floats", "Input floats", "Setup too short", "Hold too short", "Pulse too short", "Not reset" };

	return aszNames[eFault];
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFault::Init(EKicadSchemFault eTheFault, const char* szTheSchematic, const char* szTheBoard, CKicadSchemSymbol* pcSymbol, const char* szThePin, const char* szTheText)
{
	eFault = eTheFault;
	szSchematic.Init(szTheSchematic);
	szBoard.Init(szTheBoard);
	szReference.Init(pcSymbol->GetReference());
	szSymbol.Init(pcSymbol->GetUuid());
	szPin.Init(szThePin);
	szText.Init(szTheText);
	eMark = FM_None;
	szMark.Init();
	asPlaces.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFault::Kill(void)
{
	size	i;

	for (i = 0; i < asPlaces.NumElements(); i++)
	{
		asPlaces.Get(i)->szPath.Kill();
		asPlaces.Get(i)->szDesign.Kill();
	}
	asPlaces.Kill();
	szMark.Kill();
	szText.Kill();
	szPin.Kill();
	szSymbol.Kill();
	szReference.Kill();
	szBoard.Kill();
	szSchematic.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether it's at the place of the design already.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemFault::IsAt(const char* szDesign, const char* szPath)
{
	size	i;

	for (i = 0; i < asPlaces.NumElements(); i++)
	{
		if (asPlaces.Get(i)->szPath.Equals(szPath) && asPlaces.Get(i)->szDesign.Equals(szDesign))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The mark on the fault, as its board's file keeps it, into psMark, which it
// initialises.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFault::GetMark(SFaultMark* psMark)
{
	psMark->Init(eMark, GetKicadSchemFaultName(eFault), szReference.Text(), szSymbol.Text(), szPin.Text(), szMark.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemUnfoundMark::Init(const char* szSchematic, SFaultMark* psMark)
{
	szBoard.Init(szSchematic);
	sMark.Init(psMark);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemUnfoundMark::Kill(void)
{
	sMark.Kill();
	szBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// "Audio Board, No supply, IC7 pin 14 (Recorded: 3)", appended to pszText.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemUnfoundMark::GetText(CChars* pszText)
{
	CChars	szName;

	GetKicadSchemBoardName(szBoard.Text(), &szName);
	pszText->Append(szName);
	szName.Kill();
	pszText->Append(", ");
	sMark.AppendPlace(pszText);
	pszText->Append(" (");
	sMark.AppendMark(pszText);
	pszText->Append(')');
}


//////////////////////////////////////////////////////////////////////////
//
// "Audio Board B3/B2": the design's board, and the boards down to the place.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFaultPlace::AppendText(CChars* pszText)
{
	CChars	szName;

	GetKicadSchemBoardName(szDesign.Text(), &szName);
	pszText->Append(szName);
	szName.Kill();
	if (!szPath.Empty())
	{
		pszText->Append(' ');
		pszText->Append(szPath);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::Init(void)
{
	mapsFaults.Init();
	maszSchematics.Init();
	maszNoPinouts.Init();
	masUnfound.Init();
	muiDesigns = 0;
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::Kill(void)
{
	size	i;

	KillUnfound();
	maszNoPinouts.Kill();
	maszSchematics.Kill();
	for (i = 0; i < mapsFaults.NumElements(); i++)
	{
		mapsFaults.GetPtr(i)->Kill();
		free(mapsFaults.GetPtr(i));
	}
	mapsFaults.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The places of the design are checked: called once for each design, before
// its faults are added.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::StartDesign(CKicadSchemDesign* pcDesign)
{
	size	i;

	muiDesigns++;
	for (i = 0; i < pcDesign->NumPlaces(); i++)
	{
		maszSchematics.Add(pcDesign->GetPlace(i)->GetSchematic());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A fault of the pin's schematic, at the pin's place in the design.  What's
// told of it is what was where it was found first, all of it if several of the
// kind are at one pin.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::Add(EKicadSchemFault eFault, CKicadSchemDesign* pcDesign, SKicadSchemDesignPin* psPin, const char* szText)
{
	SKicadSchemPlace*		psPlace;
	SKicadSchemFault*		psFault;
	SKicadSchemFaultPlace*	psFaultPlace;
	const char*				szReference;
	size					i;

	psPlace = pcDesign->GetPlace(psPin->uiPlace);
	szReference = psPin->pcSymbol->GetReference();
	psFault = NULL;
	for (i = 0; (i < mapsFaults.NumElements()) && (psFault == NULL); i++)
	{
		psFault = mapsFaults.GetPtr(i);
		if ((psFault->eFault != eFault) || !psFault->szReference.Equals(szReference) || !psFault->szPin.Equals(psPin->pcPin->GetNumber()) || !IsSamePath(psFault->szSchematic.Text(), psPlace->GetSchematic()))
		{
			psFault = NULL;
		}
	}
	if (psFault == NULL)
	{
		psFault = NewMalloc<SKicadSchemFault>();
		psFault->Init(eFault, psPlace->GetSchematic(), pcDesign->GetPlace(psPlace->uiBoard)->GetSchematic(), psPin->pcSymbol, psPin->pcPin->GetNumber(), szText);
		mapsFaults.Add(psFault);
	}
	else if (psFault->IsAt(pcDesign->GetSchematic(), psPlace->szPath.Text()))
	{
		psFault->szText.AppendList("; ", szText, NULL);
		return;
	}
	psFaultPlace = psFault->asPlaces.Add();
	psFaultPlace->szDesign.Init(pcDesign->GetSchematic());
	psFaultPlace->szPath.Init(psPlace->szPath.Text());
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
// The pins have a fault that is their net's (uiNet, the net or the rail it's
// on), told once at each place it's on, of the first of the pins there: what's
// wrong is szBefore and the pin's name, and how many more there are szOn.  The
// pins are sorted.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::AddFirsts(EKicadSchemFault eFault, CKicadSchemDesign* pcDesign, CArrayTemplate<SKicadSchemDesignPin>* pasPins, const char* szBefore, const char* szOn)
{
	SKicadSchemDesignPin*	psFirst;
	SKicadSchemDesignPin*	psPin;
	CChars					szText;
	size					uiMore;
	size					i;

	pasPins->QuickSort(CompareKicadSchemRailPins);
	for (i = 0; i < pasPins->NumElements(); i += uiMore + 1)
	{
		psFirst = pasPins->Get(i);
		for (uiMore = 0; i + uiMore + 1 < pasPins->NumElements(); uiMore++)
		{
			psPin = pasPins->Get(i + uiMore + 1);
			if ((psPin->uiNet != psFirst->uiNet) || (psPin->uiPlace != psFirst->uiPlace))
			{
				break;
			}
		}
		szText.Init(szBefore);
		szText.Append(psFirst->pcPin->GetName());
		if (uiMore > 0)
		{
			szText.Append(", nor ");
			szText.Append(uiMore);
			szText.Append(" more pins on the same ");
			szText.Append(szOn);
		}
		Add(eFault, pcDesign, psFirst, szText.Text());
		szText.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemFaults(const void* pvFault1, const void* pvFault2)
{
	SKicadSchemFault*	psFault1;
	SKicadSchemFault*	psFault2;
	CChars				szName1;
	CChars				szName2;
	int					iResult;

	psFault1 = *(SKicadSchemFault**)pvFault1;
	psFault2 = *(SKicadSchemFault**)pvFault2;
	GetKicadSchemBoardName(psFault1->szSchematic.Text(), &szName1);
	GetKicadSchemBoardName(psFault2->szSchematic.Text(), &szName2);
	iResult = (int)psFault1->eMark - (int)psFault2->eMark;
	iResult = (iResult != 0) ? iResult : StringCompare(szName1.Text(), szName2.Text());
	szName2.Kill();
	szName1.Kill();
	iResult = (iResult != 0) ? iResult : StringCompare(psFault1->szSchematic.Text(), psFault2->szSchematic.Text());
	iResult = (iResult != 0) ? iResult : CompareNumberedNames(psFault1->szReference.Text(), psFault2->szReference.Text());
	iResult = (iResult != 0) ? iResult : CompareNumberedNames(psFault1->szPin.Text(), psFault2->szPin.Text());
	return (iResult != 0) ? iResult : (int)psFault1->eFault - (int)psFault2->eFault;
}


//////////////////////////////////////////////////////////////////////////
//
// No fault is marked.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::ClearMarks(void)
{
	size	i;

	KillUnfound();
	masUnfound.Init();
	for (i = 0; i < mapsFaults.NumElements(); i++)
	{
		mapsFaults.GetPtr(i)->eMark = FM_None;
		mapsFaults.GetPtr(i)->szMark.Clear();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::KillUnfound(void)
{
	KillRecords(&masUnfound);
}


//////////////////////////////////////////////////////////////////////////
//
// Marks the faults of the board, whose schematic is szBoard, and its sheets that
// pcMarks has marks on.  A sheet drawn more than once has one for all of them.
// Marks on no fault are kept to tell of, if the board was checked.  Sort must
// follow.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::SetMarks(const char* szBoard, CFaultMarks* pcMarks)
{
	SKicadSchemFault*		psFault;
	SFaultMark*				psMark;
	SFaultMark				sFault;
	bool					bFound;
	bool					bSame;
	size					i;
	size					j;

	for (i = 0; (i < pcMarks->NumMarks()) && (NumPlaces(szBoard) > 0); i++)
	{
		psMark = pcMarks->GetMark(i);
		bFound = false;
		for (j = 0; j < mapsFaults.NumElements(); j++)
		{
			psFault = mapsFaults.GetPtr(j);
			psFault->GetMark(&sFault);
			bSame = psMark->IsSameFault(&sFault) && IsSamePath(psFault->szBoard.Text(), szBoard);
			sFault.Kill();
			if (bSame)
			{
				bFound = true;
				psFault->eMark = psMark->eMark;
				psFault->szMark.Set(psMark->szText.Text());
			}
		}
		if (!bFound)
		{
			masUnfound.Add()->Init(szBoard, psMark);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// By their marks, the new ones first, then the board's name, the part's
// reference and the pin.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::Sort(void)
{
	mapsFaults.QuickSort(CompareKicadSchemFaults);
	maszNoPinouts.QuickSort();
}


//////////////////////////////////////////////////////////////////////////
//
// A part whose symbol's pins aren't checked, as it has no pinout to check them
// against.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::AddNoPinout(const char* szPartNumber)
{
	if (maszNoPinouts.GetIndex(szPartNumber) == ARRAY_ELEMENT_NOT_FOUND)
	{
		maszNoPinouts.Add(szPartNumber);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemFaults::NumDesigns(void) const { return muiDesigns; }
size CKicadSchemFaults::NumFaults(void) const { return mapsFaults.NumElements(); }
size CKicadSchemFaults::NumUnfoundMarks(void) const { return masUnfound.NumElements(); }
SKicadSchemUnfoundMark* CKicadSchemFaults::GetUnfoundMark(size uiIndex) { return masUnfound.Get(uiIndex); }
SKicadSchemFault* CKicadSchemFaults::GetFault(size uiIndex) { return mapsFaults.SafeGetPtr(uiIndex); }
CArrayChars* CKicadSchemFaults::GetNoPinouts(void) { return &maszNoPinouts; }


//////////////////////////////////////////////////////////////////////////
//
// How many of the faults have the mark: FM_None for the new ones.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemFaults::NumFaults(EFaultMark eMark)
{
	size	uiFaults;
	size	i;

	uiFaults = 0;
	for (i = 0; i < mapsFaults.NumElements(); i++)
	{
		uiFaults += (mapsFaults.GetPtr(i)->eMark == eMark) ? 1 : 0;
	}
	return uiFaults;
}


//////////////////////////////////////////////////////////////////////////
//
// How many places the schematic was checked at.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemFaults::NumPlaces(const char* szSchematic)
{
	size	uiPlaces;
	size	i;

	uiPlaces = 0;
	for (i = 0; i < maszSchematics.NumElements(); i++)
	{
		uiPlaces += IsSamePath(maszSchematics.GetText(i), szSchematic) ? 1 : 0;
	}
	return uiPlaces;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the fault is at every place its schematic was checked at, or its
// board has it on its own.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemFaults::IsEverywhere(SKicadSchemFault* psFault) { return (psFault->asPlaces.NumElements() >= NumPlaces(psFault->szSchematic.Text())) || psFault->IsAt(psFault->szSchematic.Text(), ""); }


//////////////////////////////////////////////////////////////////////////
//
// "IC7 pin 14: nothing supplies its 3V", appended to pszText.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::GetText(SKicadSchemFault* psFault, CChars* pszText)
{
	pszText->Append(psFault->szReference);
	pszText->Append(" pin ");
	pszText->Append(psFault->szPin);
	pszText->Append(": ");
	pszText->Append(psFault->szText);
}


//////////////////////////////////////////////////////////////////////////
//
// Where the fault is, "Audio Board B3/B2, Graphics Board", at most uiMost
// of them and how many more, appended to pszText.  Nothing if it's
// everywhere its schematic is.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::GetPlacesText(SKicadSchemFault* psFault, CChars* pszText, size uiMost)
{
	size	i;

	if (IsEverywhere(psFault))
	{
		return;
	}
	for (i = 0; (i < psFault->asPlaces.NumElements()) && (i < uiMost); i++)
	{
		if (i > 0)
		{
			pszText->Append(", ");
		}
		psFault->asPlaces.Get(i)->AppendText(pszText);
	}
	if (psFault->asPlaces.NumElements() > uiMost)
	{
		pszText->Append(" and ");
		pszText->Append(psFault->asPlaces.NumElements() - uiMost);
		pszText->Append(" more");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A line of the text file for the fault, appended to pszText.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::AppendFault(SKicadSchemFault* psFault, CChars* pszText)
{
	SFaultMark	sMark;
	CChars		szPlaces;

	pszText->Append("  ");
	pszText->Append(GetKicadSchemFaultName(psFault->eFault));
	pszText->Append(", ");
	GetText(psFault, pszText);
	szPlaces.Init();
	GetPlacesText(psFault, &szPlaces, KICAD_SCHEM_FAULT_PLACES_SHOWN);
	if (!szPlaces.Empty())
	{
		pszText->Append(" (on ");
		pszText->Append(szPlaces);
		pszText->Append(')');
	}
	szPlaces.Kill();
	if (psFault->eMark != FM_None)
	{
		psFault->GetMark(&sMark);
		pszText->Append(" (");
		sMark.AppendMark(pszText);
		pszText->Append(')');
		sMark.Kill();
	}
	pszText->AppendNewLine();
}


//////////////////////////////////////////////////////////////////////////
//
// The faults as a text file has them, appended to pszText: the new ones, those
// recorded and those that aren't faults, each schematic that has any by its
// name, and under it a line for each.  Then the marks on no fault.  They must
// have been sorted.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemFaults::GetReport(CChars* pszText)
{
	SKicadSchemFault*	psFault;
	SKicadSchemFault*	psBefore;
	CArrayChars			aszUnfound;
	CChars				szName;
	size				i;
	int					iMark;

	pszText->Append("Boards checked: ");
	pszText->Append(muiDesigns);
	pszText->AppendNewLine();
	pszText->Append("Faults: ");
	pszText->Append(NumFaults(FM_None));
	pszText->AppendNewLine();
	for (iMark = FM_Recorded; iMark < FM_Count; iMark++)
	{
		if (NumFaults((EFaultMark)iMark) > 0)
		{
			pszText->Append(GetFaultMarkName((EFaultMark)iMark));
			pszText->Append(": ");
			pszText->Append(NumFaults((EFaultMark)iMark));
			pszText->AppendNewLine();
		}
	}
	psBefore = NULL;
	for (i = 0; i < mapsFaults.NumElements(); i++)
	{
		psFault = mapsFaults.GetPtr(i);
		if ((psFault->eMark != FM_None) && ((psBefore == NULL) || (psBefore->eMark != psFault->eMark)))
		{
			pszText->AppendNewLine();
			pszText->AppendNewLine();
			pszText->Append(GetFaultMarkName(psFault->eMark));
			pszText->AppendNewLine();
			psBefore = NULL;
		}
		if ((psBefore == NULL) || !IsSamePath(psBefore->szSchematic.Text(), psFault->szSchematic.Text()))
		{
			pszText->AppendNewLine();
			GetKicadSchemBoardName(psFault->szSchematic.Text(), &szName);
			pszText->Append(szName);
			szName.Kill();
			pszText->AppendNewLine();
		}
		AppendFault(psFault, pszText);
		psBefore = psFault;
	}
	if (masUnfound.NumElements() > 0)
	{
		aszUnfound.Init();
		for (i = 0; i < masUnfound.NumElements(); i++)
		{
			masUnfound.Get(i)->GetText(aszUnfound.Add());
		}
		pszText->AppendNewLine();
		AppendKicadSchemList(pszText, KICAD_SCHEM_UNFOUND_MARKS, &aszUnfound, MAX_SIZE);
		aszUnfound.Kill();
	}
	if (maszNoPinouts.NumElements() > 0)
	{
		pszText->AppendNewLine();
		AppendKicadSchemList(pszText, KICAD_SCHEM_NO_PINOUTS, &maszNoPinouts, MAX_SIZE);
	}
}
