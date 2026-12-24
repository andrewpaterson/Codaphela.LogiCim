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
#include "BaseLib/StringHelper.h"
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

//and those, from this down, that are marks on no fault.
#define LOGICIM_UNFOUND_MARK	-2

#define LOGICIM_RECORDED_TITLE		"Mark Fault as Recorded"
#define LOGICIM_NOT_A_FAULT_TITLE	"Mark as Not a Fault"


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
	mcFaults.Check(mpLogicimCircuit->GetEditor()->GetCircuits(), mpLogicimCircuit->GetFilename(), mpLogicimCircuit->GetFamilies(), Ptr<CCircuitFonts>(mpLogicimCircuit->GetFonts()));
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
// asked for.  They follow the marks on them, which undo changes too.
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
			mcFaults.Check(pcCircuits, mpLogicimCircuit->GetFilename(), mpLogicimCircuit->GetFamilies(), Ptr<CCircuitFonts>(mpLogicimCircuit->GetFonts()));
		}
		ListFaults();
	}
	else if (mcFaults.FollowMarks(pcCircuits))
	{
		ListFaults();
	}
	szProject.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A fault under the node of its schematic.  One that isn't at every place its
// board is has those under it, unless there's only one, which it's told with.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ListFault(int32 iBoard, size uiFault)
{
	CKicadSchemFaults*	pcFaults;
	SKicadSchemFault*	psFault;
	SFaultMark			sMark;
	CChars				szText;
	int32				iFault;
	size				i;

	pcFaults = mcFaults.GetFaults();
	psFault = pcFaults->GetFault(uiFault);
	szText.Init();
	pcFaults->GetText(psFault, &szText);
	if ((psFault->asPlaces.NumElements() == 1) && !pcFaults->IsEverywhere(psFault))
	{
		szText.Append(" (on ");
		pcFaults->GetPlacesText(psFault, &szText, 1);
		szText.Append(')');
	}
	if (psFault->eMark != FM_None)
	{
		psFault->GetMark(&sMark);
		szText.Append(" (");
		sMark.AppendMark(&szText);
		szText.Append(')');
		sMark.Kill();
	}
	iFault = mpFaultTree->AddNode(iBoard, szText.Text(), NULL, GetFaultNodeData(uiFault, 0));
	szText.Kill();
	for (i = 0; (i < psFault->asPlaces.NumElements()) && (psFault->asPlaces.NumElements() > 1) && !pcFaults->IsEverywhere(psFault); i++)
	{
		szText.Init();
		psFault->asPlaces.Get(i)->AppendText(&szText);
		mpFaultTree->AddNode(iFault, szText.Text(), NULL, GetFaultNodeData(uiFault, i));
		szText.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The Faults tool window's tree: each schematic with a new fault, and its
// faults under it, then the same for those recorded and those that aren't
// faults, each under a node of its own.  Last are the marks on no fault, what
// tests found at pins that aren't there, and the parts whose pins weren't
// checked.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ListFaults(void)
{
	CKicadSchemFaults*	pcFaults;
	SKicadSchemFault*	psFault;
	SKicadSchemFault*	psBefore;
	CChars				szText;
	int32				iMark;
	int32				iBoard;
	size				i;

	pcFaults = mcFaults.GetFaults();
	mpFaultTree->RemoveAllNodes();
	if (pcFaults->NumFaults(FM_None) == 0)
	{
		mpFaultTree->AddNode(TREE_NO_NODE, (pcFaults->NumDesigns() == 0) ? "Not checked" : ((pcFaults->NumFaults() > 0) ? "No new faults" : "No faults"), NULL, LOGICIM_NO_FAULT);
	}
	iMark = TREE_NO_NODE;
	iBoard = TREE_NO_NODE;
	psBefore = NULL;
	for (i = 0; i < pcFaults->NumFaults(); i++)
	{
		psFault = pcFaults->GetFault(i);
		if ((psFault->eMark != FM_None) && ((psBefore == NULL) || (psBefore->eMark != psFault->eMark)))
		{
			iMark = mpFaultTree->AddNode(TREE_NO_NODE, GetFaultMarkName(psFault->eMark), NULL, LOGICIM_NO_FAULT);
			psBefore = NULL;
		}
		if ((psBefore == NULL) || !IsSamePath(psBefore->szSchematic.Text(), psFault->szSchematic.Text()))
		{
			GetKicadSchemBoardName(psFault->szSchematic.Text(), &szText);
			iBoard = mpFaultTree->AddNode(iMark, szText.Text(), NULL, LOGICIM_NO_FAULT);
			szText.Kill();
		}
		ListFault(iBoard, i);
		psBefore = psFault;
	}
	if (pcFaults->NumUnfoundMarks() > 0)
	{
		iBoard = mpFaultTree->AddNode(TREE_NO_NODE, KICAD_SCHEM_UNFOUND_MARKS, NULL, LOGICIM_NO_FAULT);
	}
	for (i = 0; i < pcFaults->NumUnfoundMarks(); i++)
	{
		szText.Init();
		pcFaults->GetUnfoundMark(i)->GetText(&szText);
		mpFaultTree->AddNode(iBoard, szText.Text(), NULL, LOGICIM_UNFOUND_MARK - (int64)i);
		szText.Kill();
	}
	ListFaultTexts(LOGICIM_UNPLACED_FAULTS, mcFaults.GetUnplaced());
	ListFaultTexts(LOGICIM_UNCHECKED_TIMES, mcFaults.GetUnchecked());
	ListFaultTexts(LOGICIM_POWER_UP_DATA, mcFaults.GetPowerUpData());
	ListFaultTexts(LOGICIM_STILL_CHIPS, mcFaults.GetStillChips());
	ListFaultTexts(KICAD_SCHEM_NO_PINOUTS, pcFaults->GetNoPinouts());
	mpFaultTree->ExpandAll();
}


//////////////////////////////////////////////////////////////////////////
//
// The texts under a node of their own, if there are any.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ListFaultTexts(const char* szTitle, CArrayChars* paszTexts)
{
	int32	iTitle;
	size	i;

	if (paszTexts->NumElements() == 0)
	{
		return;
	}
	iTitle = mpFaultTree->AddNode(TREE_NO_NODE, szTitle, NULL, LOGICIM_NO_FAULT);
	for (i = 0; i < paszTexts->NumElements(); i++)
	{
		mpFaultTree->AddNode(iTitle, paszTexts->GetText(i), NULL, LOGICIM_NO_FAULT);
	}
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
	if (iData < 0)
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
// The commands that mark the fault selected, for the Check menu and the Faults
// tree's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddFaultMarkItems(Ptr<CMenuContainer> pMenu)
{
	pMenu->AddItem(mpCommands->Find("Check.MarkRecorded"));
	pMenu->AddItem(mpCommands->Find("Check.MarkNotAFault"));
	pMenu->AddItem(mpCommands->Find("Check.RemoveMark"));
}


//////////////////////////////////////////////////////////////////////////
//
// The Faults tree's menu is for the node it's opened on, which is selected.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FaultTreeMenuAction(SComponentInputEvent* psEvent)
{
	int32	iNode;

	iNode = GetTreeNodeAt(mpFaultTree, psEvent);
	if ((iNode != TREE_NO_NODE) && (iNode != mpFaultTree->GetSelectedNode()))
	{
		mpFaultTree->SelectNode(iNode);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The mark on the fault selected in the Faults tool window, FM_None if it has
// none, or the mark selected that's on no fault, into psMark, which it
// initialises, and the project's file that keeps it.  False, with neither, if
// nothing is selected that can be marked.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::GetSelectedFault(SFaultMark* psMark, SProjectFile** ppsFile)
{
	CKicadSchemFaults*	pcFaults;
	SKicadSchemFault*	psFault;
	const char*			szBoard;
	int32				iNode;
	int64				iData;

	//The menus ask while the window is made, before there's a circuit or a tree.
	if (mpLogicimCircuit.IsNull() || mpFaultTree.IsNull() || (mpLogicimCircuit->GetEditor()->GetCircuits() == NULL))
	{
		return false;
	}
	iNode = mpFaultTree->GetSelectedNode();
	iData = (iNode != TREE_NO_NODE) ? mpFaultTree->GetNodeData(iNode) : LOGICIM_NO_FAULT;
	if (iData == LOGICIM_NO_FAULT)
	{
		return false;
	}
	pcFaults = mcFaults.GetFaults();
	psFault = (iData >= 0) ? pcFaults->GetFault((size)(iData & 0xFFFFFFFF)) : NULL;
	szBoard = (psFault != NULL) ? psFault->szBoard.Text() : pcFaults->GetUnfoundMark((size)(LOGICIM_UNFOUND_MARK - iData))->szBoard.Text();
	*ppsFile = FindSchematicFile(mpLogicimCircuit->GetEditor()->GetCircuits(), szBoard);
	if ((*ppsFile == NULL) || (*ppsFile)->bMissing)
	{
		return false;
	}
	if (psFault != NULL)
	{
		psFault->GetMark(psMark);
	}
	else
	{
		psMark->Init(&pcFaults->GetUnfoundMark((size)(LOGICIM_UNFOUND_MARK - iData))->sMark);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// How the fault selected in the Faults tool window is marked.  False if
// none is selected.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::GetSelectedMark(EFaultMark* peMark)
{
	SFaultMark		sMark;
	SProjectFile*	psFile;

	if (!GetSelectedFault(&sMark, &psFile))
	{
		return false;
	}
	*peMark = sMark.eMark;
	sMark.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Check, Mark Fault as Recorded, Mark as Not a Fault and Remove Fault's Mark,
// of the fault selected in the Faults tool window.  A fault's own file keeps its
// mark, so one of an included board is marked in every project.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanMarkFault(void)
{
	EFaultMark	eMark;

	return GetSelectedMark(&eMark);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanRemoveFaultMark(void)
{
	EFaultMark	eMark;

	return GetSelectedMark(&eMark) && (eMark != FM_None);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RemoveFaultMark(void) { MarkFault(FM_None, ""); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::MarkFaultRecorded(void)
{
	meMarking = FM_Recorded;
	PostDialog(LDG_MarkFault);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::MarkNotAFault(void)
{
	meMarking = FM_NotAFault;
	PostDialog(LDG_MarkFault);
}


//////////////////////////////////////////////////////////////////////////
//
// Marks the fault selected in the Faults tool window, or with FM_None takes its
// mark away: a change undo takes back.  False if nothing is selected that can
// be marked.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::MarkFault(EFaultMark eMark, const char* szText)
{
	SFaultMark		sMark;
	SProjectFile*	psFile;

	if (!GetSelectedFault(&sMark, &psFile))
	{
		return false;
	}
	sMark.eMark = eMark;
	sMark.szText.Set(szText);
	mpLogicimCircuit->GetEditor()->SetFaultMark(psFile, &sMark);
	sMark.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for what the mark says: the fault's number in its board's Faults file,
// or why it isn't one.  A mark must say something.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowMarkFaultDialog(void)
{
	SFaultMark		sMark;
	SProjectFile*	psFile;

	if (!GetSelectedFault(&sMark, &psFile))
	{
		return;
	}
	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, (meMarking == FM_Recorded) ? LOGICIM_RECORDED_TITLE : LOGICIM_NOT_A_FAULT_TITLE);
	mpMarkText = mpDialog->AddTextField((meMarking == FM_Recorded) ? "Number in the Faults file" : "Why it isn't", (sMark.eMark == meMarking) ? sMark.szText.Text() : "");
	sMark.Kill();
	OTMallocHeld<CLabel>(mpMarkReason, mpDialog->GetWindow(), msDialogLook.pcTheme->GetFont(), "");
	mpMarkReason->SetAlignment(CSH_Left, CSV_Center);
	mpDialog->AddEditor("", mpMarkReason);
	mpDialog->SetApprover(this, &CLogicimWindowContent::ApproveMarkFault);
	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		MarkFault(meMarking, mpMarkText->GetText());
	}
	mpMarkReason = NULL;
	mpMarkText = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ApproveMarkFault(void)
{
	bool	bEmpty;

	bEmpty = StrEmpty(mpMarkText->GetText());
	mpMarkReason->SetText(bEmpty ? "It can't be empty." : "");
	return !bEmpty;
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

	if (ChooseFolderAndReport(LOGICIM_CHECK_FOLDER_TITLE, "Save Faults", _FS_ "Faults.txt", gasFaultFileTypes, sizeof(gasFaultFileTypes) / sizeof(SFileChooserType), &szFolder, &szFilename))
	{
		CheckFolder(szFolder.Text(), szFilename.Text());
	}
	szFilename.Kill();
	szFolder.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for a folder of LogiCim files, and then for the text file to write
// what was found in them to, szReport in the folder to begin with.  Both are
// initialised.  False if either was cancelled.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ChooseFolderAndReport(const char* szTitle, const char* szReportTitle, const char* szReport, SFileChooserType* asTypes, size uiTypes, CChars* pszFolder, CChars* pszFilename)
{
	bool	bChosen;

	pszFolder->Init();
	pszFilename->Init();
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, szTitle, false, GetProjectDialogStart(true), asTypes, uiTypes, mapIcons.Get(LA_LoadProject), mpFileIcon);
	mpFileChooser->SetChoosesFolder();
	bChosen = mpFileChooser->Show();
	if (bChosen)
	{
		pszFolder->Set(mpFileChooser->GetChosen());
		pszFilename->Set(pszFolder->Text());
		pszFilename->Append(szReport);
		OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, szReportTitle, true, pszFilename->Text(), asTypes, uiTypes, mapIcons.Get(LA_LoadProject), mpFileIcon);
		bChosen = mpFileChooser->Show();
		pszFilename->Set(bChosen ? mpFileChooser->GetChosen() : "");
	}
	mpFileChooser = NULL;
	return bChosen;
}


//////////////////////////////////////////////////////////////////////////
//
// In a dialog, or printed with no window shown, as in a scripted check.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::TellResult(const char* szTitle, const char* szText)
{
	if (mpWindow->IsShown())
	{
		ShowMessage(szTitle, szText);
	}
	else
	{
		printf("%s\n", szText);
	}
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
	if (!cFaults.CheckFolder(szFolder, mpLogicimCircuit->GetFamilies(), Ptr<CCircuitFonts>(mpLogicimCircuit->GetFonts()), &szReport))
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
		szText.Append(cFaults.GetFaults()->NumFaults(FM_None));
		szText.Append(", in ");
		szText.Append(cFaults.GetFaults()->NumDesigns());
		szText.Append(" boards with the boards on them.");
	}
	TellResult(LOGICIM_CHECK_FOLDER_TITLE, szText.Text());
	szText.Kill();
	szReport.Kill();
	cFaults.Kill();
	return bResult;
}

