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
#include "BaseLib/FileUtil.h"
#include "BaseLib/ArrayInt.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "LogicimLib/ProjectFile.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadSchemBoardSymbols.h"
#include "KicadSchemPassives.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemBoardFiles.h"
#include "KicadSchemDesign.h"


//////////////////////////////////////////////////////////////////////////
//
// What the symbol's reference's letters say it is.  A resistor, capacitor,
// inductor, bead or fuse has two pins: one named so with more is something
// else, as a connector named C3 is.
//
//////////////////////////////////////////////////////////////////////////
EKicadSchemPart GetKicadSchemPart(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	struct SReferencePart
	{
		const char*		szLetters;
		EKicadSchemPart	ePart;
		bool			bTwoPins;
	};
	static const SReferencePart	asParts[] =
	{
		{ "IC", KSP_Chip, false }, { "U", KSP_Chip, false },
		{ "R", KSP_Resistor, true }, { "RN", KSP_Resistor, false },
		{ "C", KSP_Capacitor, true }, { "CN", KSP_Capacitor, false },
		{ "L", KSP_Series, true }, { "FB", KSP_Series, true }, { "F", KSP_Series, true },
		{ "D", KSP_Diode, false }, { "LED", KSP_Diode, false },
		{ "Q", KSP_Transistor, false },
		{ "S", KSP_Switch, false }, { "SW", KSP_Switch, false },
		{ "NT", KSP_NetTie, false },
		{ "TP", KSP_Nothing, false }, { "H", KSP_Nothing, false }, { "MH", KSP_Nothing, false }, { "FID", KSP_Nothing, false },
	};
	const char*	szReference;
	size		uiLength;
	size		i;

	szReference = pcSymbol->GetReference();
	if (pcLibSymbol->IsPower() || StrEmpty(szReference) || (szReference[0] == '#'))
	{
		return KSP_Nothing;
	}
	for (uiLength = 0; (szReference[uiLength] >= 'A') && (szReference[uiLength] <= 'Z'); uiLength++)
	{
	}
	for (i = 0; i < sizeof(asParts) / sizeof(SReferencePart); i++)
	{
		if ((StrLen(asParts[i].szLetters) == uiLength) && (strncmp(asParts[i].szLetters, szReference, uiLength) == 0))
		{
			return (asParts[i].bTwoPins && (pcLibSymbol->NumPins() > 2)) ? KSP_Outside : asParts[i].ePart;
		}
	}
	return KSP_Outside;
}


//////////////////////////////////////////////////////////////////////////
//
// Reads the schematic, as pcUse's if it isn't NULL.  bRead is whether it
// could be.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemRead::Init(const char* szSchematic, CKicadSchemSheetUse* pcUse)
{
	size					i;
	CKicadSchemSymbol*		pcSymbol;
	CKicadSchemLibSymbol*	pcLibSymbol;

	szPath.Init(szSchematic);
	cFile.Init();
	bRead = cFile.Load(szPath.Text());
	if (bRead && (pcUse != NULL))
	{
		cFile.UseSheet(pcUse);
	}
	cNetlist.Init(&cFile);
	bRead = bRead && cNetlist.Build();
	cBoard.Init(szSchematic);
	for (i = 0; bRead && (i < cFile.NumSymbols()); i++)
	{
		pcSymbol = cFile.GetSymbol(i);
		pcLibSymbol = cFile.GetLibSymbol(pcSymbol);
		if ((pcLibSymbol != NULL) && IsKicadSchemConnector(pcSymbol))
		{
			AddKicadSchemBoardConnector(&cFile, pcSymbol, pcLibSymbol, &cBoard);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A schematic with nothing in it, as a machine's own is.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemRead::InitEmpty(const char* szFilename)
{
	szPath.Init(szFilename);
	cFile.Init();
	cNetlist.Init(&cFile);
	cBoard.Init(szFilename);
	bRead = true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemRead::Kill(void)
{
	cBoard.Kill();
	cNetlist.Kill();
	cFile.Kill();
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The net's index in the netlist.
//
//////////////////////////////////////////////////////////////////////////
size SKicadSchemRead::FindNet(CKicadSchemNet* pcNet)
{
	size	i;

	for (i = 0; i < cNetlist.NumNets(); i++)
	{
		if (cNetlist.GetNet(i) == pcNet)
		{
			return i;
		}
	}
	return ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
// The variables and libraries outlive the reads.  Without libraries (NULL)
// a board's symbol has its schematic's fields alone.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemReads::Init(CKicadPathVariables* pcVariables, CKicadSymbolLibraries* pcLibraries)
{
	mpcVariables = pcVariables;
	mpcLibraries = pcLibraries;
	mapsReads.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection DuplicatedCode: CIDEExtractMethod::KillDuplicates is of another program, and alike as each frees what an array points to.
static void KillKicadSchemReads(CArrayTemplatePtr<SKicadSchemRead>* papsReads)
{
	size	i;

	for (i = 0; i < papsReads->NumElements(); i++)
	{
		papsReads->GetPtr(i)->Kill();
		free(papsReads->GetPtr(i));
	}
	papsReads->Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemReads::Kill(void)
{
	KillKicadSchemReads(&mapsReads);
	mpcLibraries = NULL;
	mpcVariables = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The schematic of the full path, read the first time it's asked for.  NULL
// if it can't be read.
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemRead* CKicadSchemReads::Get(const char* szSchematic)
{
	SKicadSchemRead*	psRead;
	CFileUtil			cFileUtil;
	size				i;

	for (i = 0; i < mapsReads.NumElements(); i++)
	{
		psRead = mapsReads.GetPtr(i);
		if (IsSamePath(psRead->szPath.Text(), szSchematic))
		{
			return psRead->bRead ? psRead : NULL;
		}
	}
	if (!cFileUtil.Exists(szSchematic))
	{
		return NULL;
	}
	psRead = NewMalloc<SKicadSchemRead>();
	psRead->Init(szSchematic, NULL);
	mapsReads.Add(psRead);
	return psRead->bRead ? psRead : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// As CKicadPathVariables::Resolve.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemReads::ResolvePath(const char* szPath, const char* szDrawnIn, CChars* pszFullPath) { return mpcVariables->Resolve(szPath, szDrawnIn, pszFullPath); }


//////////////////////////////////////////////////////////////////////////
//
// The field of a symbol drawn in the schematic szDrawnIn, or else that of
// its library symbol there, or else that of the symbol in its library.  NULL
// if none has it.
//
//////////////////////////////////////////////////////////////////////////
const char* CKicadSchemReads::GetField(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, const char* szName, const char* szDrawnIn)
{
	const char*					szValue;
	EKicadSymbolLibraryFound	eFound;

	szValue = GetKicadSchemField(pcSymbol, pcLibSymbol, szName);
	if ((szValue == NULL) && (mpcLibraries != NULL))
	{
		szValue = GetKicadSchemField(NULL, mpcLibraries->GetSymbol(pcSymbol->GetLibId(), szDrawnIn, &eFound), szName);
	}
	return szValue;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMachine::Init(const char* szProject)
{
	size	i;

	szFile.Init(szProject);
	aszBoards.Init();
	aszSchematics.Init();
	for (i = 0; i < 2; i++)
	{
		aaszPlugBoards[i].Init();
		aaszPlugConnectors[i].Init();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMachine::Kill(void)
{
	size	i;

	for (i = 0; i < 2; i++)
	{
		aaszPlugConnectors[i].Kill();
		aaszPlugBoards[i].Kill();
	}
	aszSchematics.Kill();
	aszBoards.Kill();
	szFile.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMachine::AddBoard(const char* szName, const char* szSchematic)
{
	aszBoards.Add(szName);
	aszSchematics.Add(szSchematic);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMachine::AddPlug(const char* szBoard1, const char* szConnector1, const char* szBoard2, const char* szConnector2)
{
	aaszPlugBoards[0].Add(szBoard1);
	aaszPlugConnectors[0].Add(szConnector1);
	aaszPlugBoards[1].Add(szBoard2);
	aaszPlugConnectors[1].Add(szConnector2);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection MemberNotInitialised: cUse is initialised by AddPlace, which makes every place, with what it is a use of.
void SKicadSchemPlace::Init(void)
{
	szPath.Init();
	psRead = NULL;
	bSheet = false;
	uiParent = ARRAY_ELEMENT_NOT_FOUND;
	uiBoard = ARRAY_ELEMENT_NOT_FOUND;
	uiFirstNet = 0;
	aszJoined.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemPlace::Kill(void)
{
	aszJoined.Kill();
	cUse.Kill();
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemPlace::IsSheet(void) const { return bSheet; }
const char* SKicadSchemPlace::GetSchematic(void) const { return psRead->szPath.Text(); }


//////////////////////////////////////////////////////////////////////////
//
// The reads outlive the design.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::Init(CKicadSchemReads* pcReads)
{
	mpcReads = pcReads;
	mapsPlaces.Init();
	mapsSheets.Init();
	mcParents.Init();
	masPins.Init();
	masNets.Init();
	masJoins.Init();
	masResistors.Init();
	mauiNets.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::Kill(void)
{
	size	i;

	mauiNets.Kill();
	masResistors.Kill();
	masJoins.Kill();
	for (i = 0; i < masNets.NumElements(); i++)
	{
		masNets.Get(i)->auiPlaces.Kill();
		masNets.Get(i)->apcNets.Kill();
	}
	masNets.Kill();
	masPins.Kill();
	mcParents.Kill();
	for (i = 0; i < mapsPlaces.NumElements(); i++)
	{
		mapsPlaces.GetPtr(i)->Kill();
		free(mapsPlaces.GetPtr(i));
	}
	mapsPlaces.Kill();
	KillKicadSchemReads(&mapsSheets);
	mpcReads = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The design of the schematic of the full path.  False if it can't be read.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemDesign::Build(const char* szSchematic)
{
	SKicadSchemRead*	psRead;

	psRead = mpcReads->Get(szSchematic);
	if (psRead == NULL)
	{
		return gcLogger.Error2(__METHOD__, " Schematic [", szSchematic, "] couldn't be read.", NULL);
	}
	AddPlace(psRead, "", ARRAY_ELEMENT_NOT_FOUND, NULL);
	MakeNets();
	FindResistors();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The design of the machine: a place for each of its boards, by the board's
// name, under one for the machine.  False if a schematic can't be read; the
// others are there.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemDesign::Build(SKicadSchemMachine* psMachine)
{
	SKicadSchemRead*	psRead;
	CArrayInt			aiPlaces;
	size				uiMachine;
	size				uiBoard1;
	size				uiBoard2;
	size				i;
	bool				bResult;

	psRead = NewMalloc<SKicadSchemRead>();
	psRead->InitEmpty(psMachine->szFile.Text());
	mapsSheets.Add(psRead);
	uiMachine = AddPlace(psRead, "", ARRAY_ELEMENT_NOT_FOUND, NULL);
	aiPlaces.Init();
	bResult = true;
	for (i = 0; i < psMachine->aszBoards.NumElements(); i++)
	{
		psRead = mpcReads->Get(psMachine->aszSchematics.GetText(i));
		aiPlaces.Add((psRead != NULL) ? (int)AddPlace(psRead, psMachine->aszBoards.GetText(i), uiMachine, NULL) : -1);
		bResult &= psRead != NULL;
	}
	for (i = 0; i < psMachine->aaszPlugBoards[0].NumElements(); i++)
	{
		uiBoard1 = psMachine->aszBoards.GetIndex(psMachine->aaszPlugBoards[0].GetText(i));
		uiBoard2 = psMachine->aszBoards.GetIndex(psMachine->aaszPlugBoards[1].GetText(i));
		if ((uiBoard1 != ARRAY_ELEMENT_NOT_FOUND) && (uiBoard2 != ARRAY_ELEMENT_NOT_FOUND) && (aiPlaces.GetValue(uiBoard1) >= 0) && (aiPlaces.GetValue(uiBoard2) >= 0))
		{
			JoinPlug((size)aiPlaces.GetValue(uiBoard1), psMachine->aaszPlugConnectors[0].GetText(i), (size)aiPlaces.GetValue(uiBoard2), psMachine->aaszPlugConnectors[1].GetText(i));
		}
	}
	aiPlaces.Kill();
	MakeNets();
	FindResistors();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Joins the pins of the same number of two places' connectors.  A pin only one
// of them has is on nothing.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::JoinPlug(size uiPlace1, const char* szConnector1, size uiPlace2, const char* szConnector2)
{
	SKicadSchemDesignPin*	psPin;
	CKicadSchemNet*			pcNet;
	size					i;

	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		//noinspection HelperBypassed: IsSamePath compares paths; these are names.
		if ((psPin->uiPlace == uiPlace1) && (StringCompare(psPin->pcSymbol->GetReference(), szConnector1) == 0))
		{
			pcNet = mapsPlaces.GetPtr(uiPlace2)->psRead->cNetlist.GetPinNet(szConnector2, psPin->pcPin->GetNumber());
			JoinNets(uiPlace1, psPin->pcNet, uiPlace2, pcNet);
			AddJoin(psPin, uiPlace2, pcNet);
		}
		//noinspection HelperBypassed: IsSamePath compares paths; these are names.
		else if ((psPin->uiPlace == uiPlace2) && (StringCompare(psPin->pcSymbol->GetReference(), szConnector2) == 0))
		{
			AddJoin(psPin, uiPlace1, mapsPlaces.GetPtr(uiPlace1)->psRead->cNetlist.GetPinNet(szConnector1, psPin->pcPin->GetNumber()));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The place of the schematic, with everything drawn on it: szName is what
// it's drawn as, on the place uiParent, and pcSheet its sheet if it's one.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemDesign::AddPlace(SKicadSchemRead* psRead, const char* szName, size uiParent, CKicadSchemSheet* pcSheet)
{
	SKicadSchemPlace*	psPlace;
	size				uiPlace;
	size				uiFirstPin;

	uiPlace = mapsPlaces.NumElements();
	psPlace = NewMalloc<SKicadSchemPlace>();
	psPlace->Init();
	psPlace->psRead = psRead;
	psPlace->bSheet = pcSheet != NULL;
	psPlace->uiParent = uiParent;
	psPlace->uiBoard = (pcSheet != NULL) ? mapsPlaces.GetPtr(uiParent)->uiBoard : uiPlace;
	if (uiParent != ARRAY_ELEMENT_NOT_FOUND)
	{
		psPlace->szPath.Set(mapsPlaces.GetPtr(uiParent)->szPath.Text());
		if (!psPlace->szPath.Empty())
		{
			psPlace->szPath.Append('/');
		}
		psPlace->szPath.Append(szName);
	}
	if (pcSheet != NULL)
	{
		psPlace->cUse.Init(&mapsPlaces.GetPtr(uiParent)->cUse, pcSheet);
	}
	else
	{
		psPlace->cUse.Init(psRead->cFile.GetUuid());
	}
	psPlace->uiFirstNet = mcParents.NumElements();
	mcParents.AddNum(psRead->cNetlist.NumNets());
	mapsPlaces.Add(psPlace);

	uiFirstPin = masPins.NumElements();
	AddPins(uiPlace, uiFirstPin);
	AddBoards(uiPlace);
	return uiPlace;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the pins of the place's symbols, and joins the nets a net tie ties.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AddPins(size uiPlace, size uiFirstPin)
{
	SKicadSchemPlace*		psPlace;
	CKicadSchemNet*			pcNet;
	CKicadSchemSubnet*		pcSubnet;
	SKicadSchemNetPin*		psNetPin;
	SKicadSchemDesignPin*	psPin;
	SKicadSchemDesignPin*	psOther;
	size					uiNet;
	size					i;
	size					j;

	psPlace = mapsPlaces.GetPtr(uiPlace);
	for (uiNet = 0; uiNet < psPlace->psRead->cNetlist.NumNets(); uiNet++)
	{
		pcNet = psPlace->psRead->cNetlist.GetNet(uiNet);
		for (i = 0; i < pcNet->NumSubnets(); i++)
		{
			pcSubnet = pcNet->GetSubnet(i);
			for (j = 0; j < pcSubnet->NumPins(); j++)
			{
				psNetPin = pcSubnet->GetPin(j);
				psPin = masPins.Add();
				psPin->uiPlace = uiPlace;
				psPin->uiNet = psPlace->uiFirstNet + uiNet;
				psPin->pcNet = pcNet;
				psPin->pcSymbol = psNetPin->pcSymbol;
				psPin->pcLibSymbol = psPlace->psRead->cFile.GetLibSymbol(psNetPin->pcSymbol);
				psPin->pcPin = psNetPin->pcPin;
				psPin->ePart = GetKicadSchemPart(psPin->pcSymbol, psPin->pcLibSymbol);
			}
		}
	}

	for (i = uiFirstPin; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		for (j = uiFirstPin; (psPin->ePart == KSP_NetTie) && (j < i); j++)
		{
			psOther = masPins.Get(j);
			if (psOther->pcSymbol == psPin->pcSymbol)
			{
				mcParents.Join(psOther->uiNet, psPin->uiNet);
				break;
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the boards and sheets drawn on the place.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AddBoards(size uiPlace)
{
	CKicadSchemFile*		pcFile;
	CKicadSchemSymbol*		pcSymbol;
	CKicadSchemLibSymbol*	pcLibSymbol;
	size					i;

	pcFile = &mapsPlaces.GetPtr(uiPlace)->psRead->cFile;
	for (i = 0; i < pcFile->NumSymbols(); i++)
	{
		//noinspection RepeatedExpression: a symbol and its library symbol, as each walk over a schematic's symbols starts.
		pcSymbol = pcFile->GetSymbol(i);
		pcLibSymbol = pcFile->GetLibSymbol(pcSymbol);
		if ((pcLibSymbol != NULL) && IsKicadSchemBoardReference(pcSymbol->GetReference()))
		{
			AddBoard(uiPlace, pcSymbol, pcLibSymbol);
		}
	}
	for (i = 0; i < pcFile->NumSheets(); i++)
	{
		AddSheet(uiPlace, pcFile->GetSheet(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the place's schematic, or one it's drawn in, is the schematic.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemDesign::IsDrawnIn(size uiPlace, const char* szSchematic)
{
	while (uiPlace != ARRAY_ELEMENT_NOT_FOUND)
	{
		if (IsSamePath(mapsPlaces.GetPtr(uiPlace)->GetSchematic(), szSchematic))
		{
			return true;
		}
		uiPlace = mapsPlaces.GetPtr(uiPlace)->uiParent;
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the board the symbol on the place stands for, with each of the
// symbol's pins joined to the connector's pin it is.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AddBoard(size uiPlace, CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	const char*					szDrawnIn;
	const char*					szSchematic;
	const char*					szNumber;
	CChars						szFullPath;
	SKicadSchemRead*			psRead;
	SKicadSchemPlace*			psPlace;
	CKicadSchemBoardConnector*	pcConnector;
	CKicadSchemNet*				pcNet;
	size						uiBoard;
	size						uiNumPins;
	size						i;

	szDrawnIn = mapsPlaces.GetPtr(uiPlace)->GetSchematic();
	szSchematic = mpcReads->GetField(pcSymbol, pcLibSymbol, KICAD_SCHEM_BOARD_SCHEMATIC_PROPERTY, szDrawnIn);
	if ((szSchematic == NULL) || !mpcReads->ResolvePath(szSchematic, szDrawnIn, &szFullPath))
	{
		return;
	}
	psRead = IsDrawnIn(uiPlace, szFullPath.Text()) ? NULL : mpcReads->Get(szFullPath.Text());
	szFullPath.Kill();
	if ((psRead == NULL) || !psRead->cBoard.NumberPins(pcSymbol->NumUnitPins(pcLibSymbol), mpcReads->GetField(pcSymbol, pcLibSymbol, KICAD_SCHEM_BOARD_PINOUT_PROPERTY, szDrawnIn)))
	{
		return;
	}

	uiBoard = AddPlace(psRead, pcSymbol->GetReference(), uiPlace, NULL);
	psPlace = mapsPlaces.GetPtr(uiBoard);
	uiNumPins = masPins.NumElements();
	for (i = 0; i < uiNumPins; i++)
	{
		if ((masPins.Get(i)->uiPlace == uiPlace) && (masPins.Get(i)->pcSymbol == pcSymbol))
		{
			masPins.Get(i)->ePart = KSP_Joined;
			pcConnector = psRead->cBoard.GetSymbolConnector(masPins.Get(i)->pcPin->GetNumber(), &szNumber);
			if (pcConnector != NULL)
			{
				pcNet = psRead->cNetlist.GetPinNet(pcConnector->GetReference(), szNumber);
				JoinNets(uiPlace, masPins.Get(i)->pcNet, uiBoard, pcNet);
				AddJoin(masPins.Get(i), uiBoard, pcNet);
				if (!psPlace->aszJoined.Contains(pcConnector->GetReference()))
				{
					psPlace->aszJoined.Add(pcConnector->GetReference());
				}
			}
		}
	}
	for (i = 0; i < uiNumPins; i++)
	{
		if ((masPins.Get(i)->uiPlace == uiBoard) && psPlace->aszJoined.Contains(masPins.Get(i)->pcSymbol->GetReference()))
		{
			masPins.Get(i)->ePart = KSP_Joined;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the sheet drawn on the place, read for this use of it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AddSheet(size uiPlace, CKicadSchemSheet* pcSheet)
{
	CChars				szFullPath;
	SKicadSchemRead*	psRead;
	CKicadSchemSheetUse	cUse;
	CFileUtil			cFileUtil;
	size				uiSheet;

	if (StrEmpty(pcSheet->GetSheetFile()) || !mpcReads->ResolvePath(pcSheet->GetSheetFile(), mapsPlaces.GetPtr(uiPlace)->GetSchematic(), &szFullPath))
	{
		return;
	}
	if (cFileUtil.Exists(szFullPath.Text()) && !IsDrawnIn(uiPlace, szFullPath.Text()))
	{
		cUse.Init(&mapsPlaces.GetPtr(uiPlace)->cUse, pcSheet);
		psRead = NewMalloc<SKicadSchemRead>();
		psRead->Init(szFullPath.Text(), &cUse);
		cUse.Kill();
		mapsSheets.Add(psRead);
		if (psRead->bRead)
		{
			uiSheet = AddPlace(psRead, pcSheet->GetSheetName(), uiPlace, pcSheet);
			JoinSheet(uiPlace, uiSheet, pcSheet);
		}
	}
	szFullPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Joins the sheet at the place uiSheet to the place it's drawn on: each of
// its pins to the sheet's hierarchical label of the name, and each global
// name to the same name on its board.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::JoinSheet(size uiPlace, size uiSheet, CKicadSchemSheet* pcSheet)
{
	CKicadSchemNetlist*	pcNetlist;
	CKicadSchemNetlist*	pcOther;
	CKicadSchemSubnet*	pcSubnet;
	CKicadSchemLabel*	pcLabel;
	CKicadSchemNet*		pcNet;
	size				uiNumPlaces;
	size				i;
	size				j;

	pcNetlist = &mapsPlaces.GetPtr(uiPlace)->psRead->cNetlist;
	pcOther = &mapsPlaces.GetPtr(uiSheet)->psRead->cNetlist;
	for (i = 0; i < mapsPlaces.GetPtr(uiSheet)->psRead->cFile.NumLabels(); i++)
	{
		pcLabel = mapsPlaces.GetPtr(uiSheet)->psRead->cFile.GetLabel(i);
		pcSubnet = (pcLabel->GetType() == KSLT_Hierarchical) ? pcOther->GetSubnetAt(pcLabel->GetPosition()) : NULL;
		for (j = 0; (pcSubnet != NULL) && (j < pcSheet->NumPins()); j++)
		{
			if ((StringCompare(pcSheet->GetPin(j)->GetName(), pcLabel->GetText()) == 0) && (pcNetlist->GetSubnetAt(pcSheet->GetPin(j)->GetPosition()) != NULL))
			{
				JoinNets(uiPlace, pcNetlist->GetSubnetAt(pcSheet->GetPin(j)->GetPosition())->GetNet(), uiSheet, pcSubnet->GetNet());
			}
		}
	}

	uiNumPlaces = mapsPlaces.NumElements();
	for (i = 0; i < pcOther->NumNets(); i++)
	{
		if (pcOther->GetNet(i)->GetNameSource() != KSNNS_Global)
		{
			continue;
		}
		for (j = 0; j < uiNumPlaces; j++)
		{
			if ((j != uiSheet) && (mapsPlaces.GetPtr(j)->uiBoard == mapsPlaces.GetPtr(uiSheet)->uiBoard))
			{
				pcNet = mapsPlaces.GetPtr(j)->psRead->cNetlist.GetNet((char*)pcOther->GetNet(i)->GetName());
				if ((pcNet != NULL) && (pcNet->GetNameSource() == KSNNS_Global))
				{
					JoinNets(j, pcNet, uiSheet, pcOther->GetNet(i));
				}
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Joins two places' nets.  Nothing if either is NULL.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::JoinNets(size uiPlace1, CKicadSchemNet* pcNet1, size uiPlace2, CKicadSchemNet* pcNet2)
{
	SKicadSchemPlace*	psPlace1;
	SKicadSchemPlace*	psPlace2;

	if ((pcNet1 != NULL) && (pcNet2 != NULL))
	{
		psPlace1 = mapsPlaces.GetPtr(uiPlace1);
		psPlace2 = mapsPlaces.GetPtr(uiPlace2);
		mcParents.Join(psPlace1->uiFirstNet + psPlace1->psRead->FindNet(pcNet1), psPlace2->uiFirstNet + psPlace2->psRead->FindNet(pcNet2));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AddJoin(SKicadSchemDesignPin* psPin, size uiOther, CKicadSchemNet* pcOtherNet)
{
	SKicadSchemJoin*	psJoin;

	psJoin = masJoins.Add();
	psPin->ePart = KSP_Joined;
	psJoin->sPin = *psPin;
	psJoin->uiOther = uiOther;
	psJoin->pcOtherNet = pcOtherNet;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the design's nets of the places' that are joined, and puts each
// one's pins together, leaving out those that only join places and the
// others of a pin that all the units of a symbol have.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::MakeNets(void)
{
	CArrayTemplate<SKicadSchemDesignPin>	asPins;
	SKicadSchemDesignNet*					psNet;
	SKicadSchemDesignPin*					psPin;
	SKicadSchemDesignPin*					psOther;
	SKicadSchemPlace*						psPlace;
	size									uiRoot;
	size									uiPin;
	size									i;
	size									j;
	bool									bAnother;

	for (i = 0; i < mcParents.NumElements(); i++)
	{
		*mauiNets.Add() = ARRAY_ELEMENT_NOT_FOUND;
	}
	for (i = 0; i < mapsPlaces.NumElements(); i++)
	{
		psPlace = mapsPlaces.GetPtr(i);
		for (j = 0; j < psPlace->psRead->cNetlist.NumNets(); j++)
		{
			uiRoot = mcParents.Find(psPlace->uiFirstNet + j);
			if (*mauiNets.Get(uiRoot) == ARRAY_ELEMENT_NOT_FOUND)
			{
				*mauiNets.Get(uiRoot) = masNets.NumElements();
				psNet = masNets.Add();
				psNet->uiFirstPin = 0;
				psNet->uiNumPins = 0;
				psNet->apcNets.Init();
				psNet->auiPlaces.Init();
			}
			psNet = masNets.Get(*mauiNets.Get(uiRoot));
			psNet->apcNets.Add(psPlace->psRead->cNetlist.GetNet(j));
			psNet->auiPlaces.Add(&i);
		}
	}

	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		psPin->uiNet = *mauiNets.Get(mcParents.Find(psPin->uiNet));
		masNets.Get(psPin->uiNet)->uiNumPins += (psPin->ePart != KSP_Joined) ? 1 : 0;
	}
	for (i = 0; i < masJoins.NumElements(); i++)
	{
		psPin = &masJoins.Get(i)->sPin;
		psPin->uiNet = *mauiNets.Get(mcParents.Find(psPin->uiNet));
	}
	for (i = 0; i < mauiNets.NumElements(); i++)
	{
		*mauiNets.Get(i) = *mauiNets.Get(mcParents.Find(i));
	}
	uiPin = 0;
	for (i = 0; i < masNets.NumElements(); i++)
	{
		psNet = masNets.Get(i);
		psNet->uiFirstPin = uiPin;
		uiPin += psNet->uiNumPins;
		psNet->uiNumPins = 0;
	}
	asPins.Init();
	asPins.Resize(uiPin);
	for (i = 0; i < masPins.NumElements(); i++)
	{
		psPin = masPins.Get(i);
		if (psPin->ePart == KSP_Joined)
		{
			continue;
		}
		psNet = masNets.Get(psPin->uiNet);
		bAnother = false;
		for (j = 0; (j < psNet->uiNumPins) && !bAnother; j++)
		{
			psOther = asPins.Get(psNet->uiFirstPin + j);
			bAnother = (psOther->uiPlace == psPin->uiPlace) && (StringCompare(psOther->pcPin->GetNumber(), psPin->pcPin->GetNumber()) == 0) && (StringCompare(psOther->pcSymbol->GetReference(), psPin->pcSymbol->GetReference()) == 0);
		}
		if (!bAnother)
		{
			*asPins.Get(psNet->uiFirstPin + psNet->uiNumPins) = *psPin;
			psNet->uiNumPins++;
		}
	}

	//Those left out had room made for them, which is closed.
	uiPin = 0;
	for (i = 0; i < masNets.NumElements(); i++)
	{
		psNet = masNets.Get(i);
		for (j = 0; j < psNet->uiNumPins; j++)
		{
			*asPins.Get(uiPin + j) = *asPins.Get(psNet->uiFirstPin + j);
		}
		psNet->uiFirstPin = uiPin;
		uiPin += psNet->uiNumPins;
	}
	asPins.Resize(uiPin);
	masPins.Kill();
	masPins = asPins;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::FindResistors(void)
{
	CArrayKicadSchemPassiveElement	asElements;
	SKicadSchemPassiveElement*		psElement;
	SKicadSchemDesignResistor*		psResistor;
	SKicadSchemPlace*				psPlace;
	size							uiPlace;
	size							i;

	for (uiPlace = 0; uiPlace < mapsPlaces.NumElements(); uiPlace++)
	{
		psPlace = mapsPlaces.GetPtr(uiPlace);
		asElements.Init();
		GetKicadSchemPassiveElements(&psPlace->psRead->cFile, &psPlace->psRead->cNetlist, true, &asElements);
		for (i = 0; i < asElements.NumElements(); i++)
		{
			psElement = asElements.Get(i);
			if ((psElement->apcNets[0] != NULL) && (psElement->apcNets[1] != NULL))
			{
				psResistor = masResistors.Add();
				psResistor->uiPlace = uiPlace;
				psResistor->pcSymbol = psElement->pcSymbol;
				psResistor->auiNets[0] = FindNet(uiPlace, psElement->apcNets[0]);
				psResistor->auiNets[1] = FindNet(uiPlace, psElement->apcNets[1]);
				psResistor->bBussed = psElement->bBussed;
				psResistor->fOhms = psElement->fValue;
			}
		}
		asElements.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The design's net that the place's net, by its schematic, is in.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemDesign::FindNet(size uiPlace, CKicadSchemNet* pcNet)
{
	SKicadSchemPlace*	psPlace;

	psPlace = mapsPlaces.GetPtr(uiPlace);
	return *mauiNets.Get(psPlace->uiFirstNet + psPlace->psRead->FindNet(pcNet));
}


//////////////////////////////////////////////////////////////////////////
//
// Pins of one symbol at one place together.
//
//////////////////////////////////////////////////////////////////////////
int CompareKicadSchemPinSymbols(const void* pvPin1, const void* pvPin2)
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
// The pin as it's told of from uiFromPlace, "IC4 pin 4", with its board if that's
// another.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::AppendPin(SKicadSchemDesignPin* psPin, size uiFromPlace, CChars* pszText)
{
	CChars	szBoard;

	pszText->Append(psPin->pcSymbol->GetReference());
	pszText->Append(" pin ");
	pszText->Append(psPin->pcPin->GetNumber());
	if (psPin->uiPlace != uiFromPlace)
	{
		GetKicadSchemBoardName(GetPlace(psPin->uiPlace)->GetSchematic(), &szBoard);
		pszText->Append((GetPlace(psPin->uiPlace)->psRead == GetPlace(uiFromPlace)->psRead) ? " of another " : " of ");
		pszText->Append(szBoard);
		szBoard.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the elements of pcGroups (initialised, with none) the design's nets,
// and joins those on the pins of each symbol that is one of aeParts.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemDesign::JoinAcross(EKicadSchemPart* aeParts, size uiNumParts, CUnionFind* pcGroups)
{
	CArrayTemplate<SKicadSchemDesignPin>	asPins;
	size									i;
	size									j;

	pcGroups->AddNum(masNets.NumElements());
	asPins.Init();
	for (i = 0; i < masPins.NumElements(); i++)
	{
		for (j = 0; j < uiNumParts; j++)
		{
			if (masPins.Get(i)->ePart == aeParts[j])
			{
				asPins.Add(masPins.Get(i));
			}
		}
	}
	asPins.QuickSort(CompareKicadSchemPinSymbols);
	for (i = 1; i < asPins.NumElements(); i++)
	{
		if (CompareKicadSchemPinSymbols(asPins.Get(i - 1), asPins.Get(i)) == 0)
		{
			pcGroups->Join(asPins.Get(i - 1)->uiNet, asPins.Get(i)->uiNet);
		}
	}
	asPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CKicadSchemDesign::GetSchematic(void) { return mapsPlaces.GetPtr(0)->GetSchematic(); }
size CKicadSchemDesign::NumPlaces(void) const { return mapsPlaces.NumElements(); }
SKicadSchemPlace* CKicadSchemDesign::GetPlace(size uiIndex) { return mapsPlaces.SafeGetPtr(uiIndex); }
size CKicadSchemDesign::NumNets(void) const { return masNets.NumElements(); }
SKicadSchemDesignNet* CKicadSchemDesign::GetNet(size uiIndex) { return masNets.SafeGet(uiIndex); }
size CKicadSchemDesign::NumJoins(void) { return masJoins.NumElements(); }
SKicadSchemJoin* CKicadSchemDesign::GetJoin(size uiIndex) { return masJoins.Get(uiIndex); }
size CKicadSchemDesign::NumResistors(void) { return masResistors.NumElements(); }
SKicadSchemDesignResistor* CKicadSchemDesign::GetResistor(size uiIndex) { return masResistors.Get(uiIndex); }
size CKicadSchemDesign::NumPins(void) { return masPins.NumElements(); }
SKicadSchemDesignPin* CKicadSchemDesign::GetNetPin(size uiNet, size uiIndex) { return masPins.Get(masNets.Get(uiNet)->uiFirstPin + uiIndex); }

