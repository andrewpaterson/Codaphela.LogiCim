/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogiCim

Codaphela LogiCim is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogiCim is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Codaphela LogiCim.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include "BaseLib/FileCompare.h"
#include "BaseLib/TextFile.h"
#include "WindowLib/FileChooser.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimWindowContent.h"
#include "LogicimWindowContentInternal.h"


#define LOGICIM_CHECK_FOLDER_TITLE	"Check Folder for Faults"

//The Faults tree's nodes that are a board or say something, not a fault.
#define LOGICIM_NO_FAULT	-1


//The faults file chooser's Files of Type.
static SFileChooserType gasFaultFileTypes[] =
{
	{ "Text Files (*.txt)", "txt" },
	{ "All Files", NULL },
};


//////////////////////////////////////////////////////////////////////////
//
// Check, Check for Faults: the project's schematics are checked and their
// faults listed in the Faults tool window, which is shown.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::CheckForFaults(void)
{
	mcFaults.Check(mpLogicimCircuit->GetEditor()->GetCircuits(), mpLogicimCircuit->GetFilename(), mpLogicimCircuit->GetFamilies());
	ListFaults();
	ShowToolWindow(LOGICIM_FAULTS_PANE);
}


//////////////////////////////////////////////////////////////////////////
//
// The project has a schematic to check.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanCheckForFaults(void)
{
	CArrayChars	aszSchematics;
	bool		bAny;

	if (mpLogicimCircuit.IsNull() || (mpLogicimCircuit->GetEditor()->GetCircuits() == NULL))
	{
		return false;
	}
	aszSchematics.Init();
	GetProjectSchematics(mpLogicimCircuit->GetEditor()->GetCircuits(), &aszSchematics);
	bAny = aszSchematics.NumElements() > 0;
	aszSchematics.Kill();
	return bAny;
}


//////////////////////////////////////////////////////////////////////////
//
// If the project is another than the Faults tool window's, its faults are
// listed if the window can be seen, and otherwise it's empty until they're
// asked for.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FollowProjectFaults(void)
{
	Ptr<CDockPane>	pPane;
	CCircuitViews*	pcCircuits;
	CChars			szProject;

	pcCircuits = mpLogicimCircuit->GetEditor()->GetCircuits();
	szProject.Init(mpLogicimCircuit->GetFilename());
	szProject.Append('|');
	szProject.Append((pcCircuits != NULL) ? pcCircuits->GetOwnFile()->sSource.szSchematic.Text() : "");
	if (!szProject.Equals(mszFaultsProject))
	{
		mszFaultsProject.Set(szProject.Text());
		mcFaults.Clear();
		pPane = mpDock->GetPane(LOGICIM_FAULTS_PANE);
		if (mpDock->IsPaneVisible(pPane) && CanCheckForFaults())
		{
			mcFaults.Check(pcCircuits, mpLogicimCircuit->GetFilename(), mpLogicimCircuit->GetFamilies());
		}
		ListFaults();
	}
	szProject.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The Faults tool window's tree: each schematic with a fault, and its faults
// under it.  A fault that isn't at every place its board is has those under
// it, unless there's only one, which it's told with.  Last are the parts whose
// pins weren't checked.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ListFaults(void)
{
	CKicadSchemFaults*	pcFaults;
	SKicadSchemFault*	psFault;
	CChars				szText;
	int32				iBoard;
	int32				iFault;
	size				i;
	size				j;

	pcFaults = mcFaults.GetFaults();
	mpFaultTree->RemoveAllNodes();
	if (pcFaults->NumFaults() == 0)
	{
		mpFaultTree->AddNode(TREE_NO_NODE, (pcFaults->NumDesigns() > 0) ? "No faults" : "Not checked", NULL, LOGICIM_NO_FAULT);
	}
	iBoard = TREE_NO_NODE;
	for (i = 0; i < pcFaults->NumFaults(); i++)
	{
		psFault = pcFaults->GetFault(i);
		if ((i == 0) || (CompareFileNamesNTFS(pcFaults->GetFault(i - 1)->szSchematic.Text(), psFault->szSchematic.Text()) != 0))
		{
			GetKicadSchemBoardName(psFault->szSchematic.Text(), &szText);
			iBoard = mpFaultTree->AddNode(TREE_NO_NODE, szText.Text(), NULL, LOGICIM_NO_FAULT);
			szText.Kill();
		}
		szText.Init();
		pcFaults->GetText(psFault, &szText);
		if ((psFault->asPlaces.NumElements() == 1) && !pcFaults->IsEverywhere(psFault))
		{
			szText.Append(" (on ");
			pcFaults->GetPlacesText(psFault, &szText, 1);
			szText.Append(')');
		}
		iFault = mpFaultTree->AddNode(iBoard, szText.Text(), NULL, GetFaultNodeData(i, 0));
		szText.Kill();
		for (j = 0; (j < psFault->asPlaces.NumElements()) && (psFault->asPlaces.NumElements() > 1) && !pcFaults->IsEverywhere(psFault); j++)
		{
			szText.Init();
			psFault->asPlaces.Get(j)->AppendText(&szText);
			mpFaultTree->AddNode(iFault, szText.Text(), NULL, GetFaultNodeData(i, j));
			szText.Kill();
		}
	}
	if (pcFaults->GetNoPinouts()->NumElements() > 0)
	{
		iBoard = mpFaultTree->AddNode(TREE_NO_NODE, KICAD_SCHEM_NO_PINOUTS, NULL, LOGICIM_NO_FAULT);
	}
	for (i = 0; i < pcFaults->GetNoPinouts()->NumElements(); i++)
	{
		mpFaultTree->AddNode(iBoard, pcFaults->GetNoPinouts()->GetText(i), NULL, LOGICIM_NO_FAULT);
	}
	mpFaultTree->ExpandAll();
}


//////////////////////////////////////////////////////////////////////////
//
// A node's data: which fault it is, and which of its places.
//
//////////////////////////////////////////////////////////////////////////
int64 CLogicimWindowContent::GetFaultNodeData(size uiFault, size uiPlace) { return ((int64)uiPlace << 32) | (int64)uiFault; }


//////////////////////////////////////////////////////////////////////////
//
// A click on a fault goes to the part it's of (a step for Back), selected
// and in the middle, in the instance of its board the fault is at.  The
// status bar says if the project no longer has it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FaultSelected(void)
{
	SKicadSchemFault*		psFault;
	SKicadSchemFaultPart	sPart;
	SLogicimGoToTarget		sTarget;
	CCircuitEditor*			pcEditor;
	CChars					szMessage;
	int32					iNode;
	int64					iData;
	bool					bShown;

	iNode = mpFaultTree->GetSelectedNode();
	iData = (iNode != TREE_NO_NODE) ? mpFaultTree->GetNodeData(iNode) : LOGICIM_NO_FAULT;
	if (iData == LOGICIM_NO_FAULT)
	{
		return;
	}
	psFault = mcFaults.GetFaults()->GetFault((size)(iData & 0xFFFFFFFF));
	pcEditor = mpLogicimCircuit->GetEditor();
	sPart.Init();
	bShown = FindFaultPart(pcEditor->GetCircuits(), mpLogicimCircuit->GetFilename(), pcEditor->GetTopCircuit(), psFault, psFault->asPlaces.Get((size)(iData >> 32)), &sPart);
	if (bShown)
	{
		sTarget.Init(sPart.pcFrom->GetKey(), sPart.szPath.Text(), sPart.uiComponent);
		bShown = GoToTarget(&sTarget);
		sTarget.Kill();
	}
	sPart.Kill();
	if (!bShown)
	{
		szMessage.Init(psFault->szReference.Text());
		szMessage.Append(" isn't in the project: convert it again from KiCad.");
		mpMessageInfo->SetText(szMessage.Text());
		szMessage.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowFaults(void) { ShowToolWindow(LOGICIM_FAULTS_PANE); }
Ptr<CTreeContainer> CLogicimWindowContent::GetFaultTree(void) const { return mpFaultTree; }


//////////////////////////////////////////////////////////////////////////
//
// Check, Check Folder for Faults: a dialog.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RequestCheckFolder(void) { PostDialog(LDG_CheckFolder); }


//////////////////////////////////////////////////////////////////////////
//
// Asks for the folder of LogiCim files whose schematics are checked, and the
// text file to write the faults to.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowCheckFolderDialog(void)
{
	CChars	szFolder;
	CChars	szFilename;
	bool	bChosen;

	szFolder.Init();
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, LOGICIM_CHECK_FOLDER_TITLE, false, GetProjectDialogStart(true), gasFaultFileTypes, sizeof(gasFaultFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	mpFileChooser->SetChoosesFolder();
	bChosen = mpFileChooser->Show();
	if (bChosen)
	{
		szFolder.Set(mpFileChooser->GetChosen());
		szFilename.Init(szFolder.Text());
		szFilename.Append(_FS_ "Faults.txt");
		OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, "Save Faults", true, szFilename.Text(), gasFaultFileTypes, sizeof(gasFaultFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
		if (mpFileChooser->Show())
		{
			CheckFolder(szFolder.Text(), mpFileChooser->GetChosen());
		}
		szFilename.Kill();
	}
	mpFileChooser = NULL;
	szFolder.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Checks every schematic that a LogiCim file under the folder was converted
// from and writes their faults to the text file.  How many there are is told
// in a dialog, or printed with no window shown.  False if there was none to
// check, or the file couldn't be written.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CheckFolder(const char* szFolder, const char* szFilename)
{
	CLogicimFaults	cFaults;
	CChars			szReport;
	CChars			szText;
	CTextFile		cFile;
	bool			bResult;

	cFaults.Init();
	szReport.Init();
	szText.Init();
	if (!cFaults.CheckFolder(szFolder, mpLogicimCircuit->GetFamilies(), &szReport))
	{
		szText.Append("No LogiCim file under the folder was converted from KiCad.");
		bResult = false;
	}
	else
	{
		cFile.Init(szReport.Text());
		bResult = cFile.Write(szFilename);
		cFile.Kill();
		szText.Append(bResult ? "Faults: " : "The file couldn't be written.  Faults: ");
		szText.Append(cFaults.GetFaults()->NumFaults());
		szText.Append(", in ");
		szText.Append(cFaults.GetFaults()->NumDesigns());
		szText.Append(" boards with the boards on them.");
	}
	if (mpWindow->IsShown())
	{
		ShowMessage(LOGICIM_CHECK_FOLDER_TITLE, szText.Text());
	}
	else
	{
		printf("%s\n", szText.Text());
	}
	szText.Kill();
	szReport.Kill();
	cFaults.Kill();
	return bResult;
}

