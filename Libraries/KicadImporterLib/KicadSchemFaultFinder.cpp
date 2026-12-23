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
#include "BaseLib/StringHelper.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimLib/InstancePath.h"
#include "LogicimLib/PlugView.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "KicadSchemBoardFiles.h"
#include "KicadSchemFaultFinder.h"


//In a LogiCim file, two boards plugged together (CPlugView).
#define LOGICIM_PLUG	"<Plug "


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFaultPart::Init(void)
{
	pcFrom = NULL;
	szPath.Init();
	uiComponent = ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemFaultPart::Kill(void)
{
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMarks::Init(SProjectFile* psFile)
{
	szSchematic.Init(psFile->sSource.szSchematic);
	cMarks.Init();
	cMarks.Copy(&psFile->cMarks);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemMarks::Kill(void)
{
	cMarks.Kill();
	szSchematic.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void KillKicadSchemMarks(CArrayKicadSchemMarks* pasMarks)
{
	size	i;

	for (i = 0; i < pasMarks->NumElements(); i++)
	{
		pasMarks->Get(i)->Kill();
	}
	pasMarks->Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The schematics that the project's file, and the files it includes, were
// converted from, those that are there.
//
//////////////////////////////////////////////////////////////////////////
void GetProjectSchematics(CCircuitViews* pcCircuits, CArrayChars* paszSchematics)
{
	SProjectFile*	psFile;
	CFileUtil		cFileUtil;
	size			i;

	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		psFile = pcCircuits->GetFile(i);
		if (!psFile->sSource.IsEmpty() && cFileUtil.Exists(psFile->sSource.szSchematic.Text()))
		{
			paszSchematics->Add(psFile->sSource.szSchematic.Text());
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The project's full path, or its main circuit's name if it has none.
//
//////////////////////////////////////////////////////////////////////////
static void GetProjectName(CCircuitViews* pcCircuits, const char* szProject, CChars* pszName)
{
	if (StrEmpty(szProject))
	{
		pszName->Init(pcCircuits->GetMain(pcCircuits->GetOwnFile())->GetTypeName());
	}
	else
	{
		GetFullPath(pszName, szProject);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The machine that the project's main circuit is, if boards are plugged
// together in it: its instances of boards converted from KiCad, and its
// plugs.  szProject is its file, empty if it was never saved.
//
//////////////////////////////////////////////////////////////////////////
void GetProjectMachine(CCircuitViews* pcCircuits, const char* szProject, CArrayKicadSchemMachine* pasMachines)
{
	CCircuitView*			pcMain;
	CCircuitInstanceView*	pcInstance;
	SKicadSchemMachine*		psMachine;
	SPlugEnd*				psEnd1;
	SPlugEnd*				psEnd2;
	CArrayTemplatePtr<CPlugView>	apcPlugs;
	CChars					szFile;
	size					i;

	pcMain = pcCircuits->GetMain(pcCircuits->GetOwnFile());
	apcPlugs.Init();
	for (i = 0; (pcMain != NULL) && (i < pcMain->NumComponents()); i++)
	{
		if (pcMain->GetComponent(i)->GetPlugView() != NULL)
		{
			apcPlugs.Add(pcMain->GetComponent(i)->GetPlugView());
		}
	}
	if (apcPlugs.NumElements() > 0)
	{
		psMachine = pasMachines->Add();
		GetProjectName(pcCircuits, szProject, &szFile);
		psMachine->Init(szFile.Text());
		szFile.Kill();
		for (i = 0; i < pcMain->NumComponents(); i++)
		{
			pcInstance = pcMain->GetComponent(i)->GetCircuitInstanceView();
			if ((pcInstance != NULL) && (pcInstance->GetInstanceCircuitView() != NULL) && !pcInstance->GetInstanceCircuitView()->GetFile()->sSource.IsEmpty())
			{
				psMachine->AddBoard(pcMain->GetComponent(i)->GetName(), pcInstance->GetInstanceCircuitView()->GetFile()->sSource.szSchematic.Text());
			}
		}
		for (i = 0; i < apcPlugs.NumElements(); i++)
		{
			psEnd1 = apcPlugs.GetPtr(i)->GetEnd(0);
			psEnd2 = apcPlugs.GetPtr(i)->GetEnd(1);
			psMachine->AddPlug(psEnd1->szBoard.Text(), psEnd1->szConnector.Text(), psEnd2->szBoard.Text(), psEnd2->szConnector.Text());
		}
	}
	apcPlugs.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The schematics that the LogiCim files under the folder, and in the folders
// in it, were converted from, whether they're there or not and whether the
// files were edited since or not, the machines that are there, and the marks
// on the schematics' faults.
//
//////////////////////////////////////////////////////////////////////////
void FindFolderSchematics(const char* szFolder, CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CArrayKicadSchemMarks* pasMarks)
{
	CFileUtil		cFileUtil;
	CArrayChars		aszFiles;
	CCircuitViews	cCircuits;
	size			i;

	aszFiles.Init();
	cFileUtil.FindFilesWithExtension(szFolder, "xml", &aszFiles, true, false);
	aszFiles.QuickSort();
	for (i = 0; i < aszFiles.NumElements(); i++)
	{
		cCircuits.Init();
		if ((IsTextInFile(aszFiles.GetText(i), KICAD_SCHEM_CONVERTED) || IsTextInFile(aszFiles.GetText(i), LOGICIM_PLUG)) && LoadCircuitsFile(&cCircuits, NULL, NULL, NULL, aszFiles.GetText(i)))
		{
			if (!cCircuits.GetOwnFile()->sSource.IsEmpty())
			{
				paszSchematics->Add(cCircuits.GetOwnFile()->sSource.szSchematic.Text());
				pasMarks->Add()->Init(cCircuits.GetOwnFile());
			}
			GetProjectMachine(&cCircuits, aszFiles.GetText(i), pasMachines);
		}
		cCircuits.Kill();
	}
	aszFiles.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The project's file, its own or one it includes, that was converted from the
// schematic.  NULL if none was.
//
//////////////////////////////////////////////////////////////////////////
SProjectFile* FindSchematicFile(CCircuitViews* pcCircuits, const char* szSchematic)
{
	size	i;

	for (i = 0; i < pcCircuits->NumFiles(); i++)
	{
		if (IsSamePath(pcCircuits->GetFile(i)->sSource.szSchematic.Text(), szSchematic))
		{
			return pcCircuits->GetFile(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The part of the circuit that was converted from the symbol, or else the one
// of the name.  ARRAY_ELEMENT_NOT_FOUND if it has neither.
//
//////////////////////////////////////////////////////////////////////////
static size FindSymbolComponent(CCircuitView* pcCircuit, const char* szSymbol, const char* szName)
{
	CComponentView*	pcComponent;
	size			i;

	for (i = 0; (i < pcCircuit->NumComponents()) && !StrEmpty(szSymbol); i++)
	{
		if (StringCompare(pcCircuit->GetComponent(i)->GetSchematicSymbol(), szSymbol) == 0)
		{
			return i;
		}
	}
	pcComponent = pcCircuit->FindComponent(szName);
	return (pcComponent != NULL) ? pcCircuit->FindComponentIndex(pcComponent) : ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds a line for each mark of the file that is on a part, or a pin of one of
// the board's connectors, that the file doesn't have.
//
//////////////////////////////////////////////////////////////////////////
void GetMarksGone(CCircuitViews* pcCircuits, SProjectFile* psFile, CArrayChars* paszGone)
{
	SKicadSchemUnfoundMark	sGone;
	SFaultMark*				psMark;
	CCircuitConnector*		pcConnector;
	bool					bFound;
	size					i;
	size					j;

	for (i = 0; i < psFile->cMarks.NumMarks(); i++)
	{
		psMark = psFile->cMarks.GetMark(i);
		pcConnector = psFile->sSource.GetConnector(psMark->szPart.Text());
		bFound = (pcConnector != NULL) && pcConnector->HasPlace(psMark->szPin.Text());
		for (j = 0; (j < pcCircuits->NumCircuits()) && !bFound; j++)
		{
			bFound = (pcCircuits->Get(j)->GetFile() == psFile) && (FindSymbolComponent(pcCircuits->Get(j), psMark->szSymbol.Text(), psMark->szPart.Text()) != ARRAY_ELEMENT_NOT_FOUND);
		}
		if (!bFound)
		{
			sGone.szBoard.Init(psFile->sSource.szSchematic);
			sGone.sMark.Init(psMark);
			sGone.GetText(paszGone->Add());
			sGone.Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The instance path of the first instance of the circuit in pcTop, or in the
// instances there, appended to pszPath.  False if there's none.
//
//////////////////////////////////////////////////////////////////////////
static bool FindCircuitPath(CCircuitView* pcTop, CCircuitView* pcCircuit, CChars* pszPath)
{
	CCircuitInstanceView*	pcInstance;
	CChars					szPath;
	size					i;
	bool					bFound;

	if (pcTop == pcCircuit)
	{
		return true;
	}
	bFound = false;
	for (i = 0; (i < pcTop->NumComponents()) && !bFound; i++)
	{
		pcInstance = pcTop->GetComponent(i)->GetCircuitInstanceView();
		if ((pcInstance != NULL) && (pcInstance->GetInstanceCircuitView() != NULL))
		{
			szPath.Init(pszPath->Text());
			AppendInstancePathStep(&szPath, i, pcTop->GetComponent(i)->GetName());
			bFound = FindCircuitPath(pcInstance->GetInstanceCircuitView(), pcCircuit, &szPath);
			if (bFound)
			{
				pszPath->Set(szPath.Text());
			}
			szPath.Kill();
		}
	}
	return bFound;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit at the fault's place, by the names of the instances down to it
// from pcCircuit, whose instance path is appended to pszPath.  NULL if there's
// no longer one.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* FollowFaultPlace(CCircuitView* pcCircuit, const char* szPlace, CChars* pszPath)
{
	CChars				szAll;
	CArrayChars			aszSteps;
	CComponentView*		pcInstance;
	size				i;

	szAll.Init(szPlace);
	aszSteps.Init();
	if (!szAll.Empty())
	{
		szAll.Split(&aszSteps, '/');
	}
	for (i = 0; (i < aszSteps.NumElements()) && (pcCircuit != NULL); i++)
	{
		pcInstance = pcCircuit->FindInstance(aszSteps.GetText(i));
		if (pcInstance == NULL)
		{
			pcCircuit = NULL;
			break;
		}
		AppendInstancePathStep(pszPath, pcCircuit->FindComponentIndex(pcInstance), pcInstance->GetName());
		pcCircuit = pcInstance->GetCircuitInstanceView()->GetInstanceCircuitView();
	}
	aszSteps.Kill();
	szAll.Kill();
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The part a fault is of, at one of its places: in the circuit simulated,
// pcTop, if the board (or this machine, szProject) the fault was found in is
// there, or else in that board
// on its own.  A part is known by the symbol it was converted from, or else by
// its name.  False if the project no longer has it.
//
//////////////////////////////////////////////////////////////////////////
bool FindFaultPart(CCircuitViews* pcCircuits, const char* szProject, CCircuitView* pcTop, SKicadSchemFault* psFault, SKicadSchemFaultPlace* psPlace, SKicadSchemFaultPart* psPart)
{
	CCircuitView*	pcBoard;
	CCircuitView*	pcCircuit;
	SProjectFile*	psFile;
	CChars			szName;

	GetProjectName(pcCircuits, szProject, &szName);
	pcBoard = IsSamePath(szName.Text(), psPlace->szDesign.Text()) ? pcCircuits->GetMain(pcCircuits->GetOwnFile()) : NULL;
	szName.Kill();
	psFile = (pcBoard == NULL) ? FindSchematicFile(pcCircuits, psPlace->szDesign.Text()) : NULL;
	pcBoard = (psFile != NULL) ? pcCircuits->GetMain(psFile) : pcBoard;
	if (pcBoard == NULL)
	{
		return false;
	}
	psPart->pcFrom = ((pcTop != NULL) && FindCircuitPath(pcTop, pcBoard, &psPart->szPath)) ? pcTop : pcBoard;
	pcCircuit = FollowFaultPlace(pcBoard, psPlace->szPath.Text(), &psPart->szPath);
	psPart->uiComponent = (pcCircuit != NULL) ? FindSymbolComponent(pcCircuit, psFault->szSymbol.Text(), psFault->szReference.Text()) : ARRAY_ELEMENT_NOT_FOUND;
	return psPart->uiComponent != ARRAY_ELEMENT_NOT_FOUND;
}

