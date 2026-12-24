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
#include <stdlib.h>
#include "BaseLib/Logger.h"
#include "BaseLib/NumberControl.h"
#include "BaseLib/TypeNames.h"
#include "BaseLib/TypeConverter.h"
#include "BaseLib/GlobalMemory.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "StandardLib/Objects.h"
#include "ThreadLib/WorkerThreadJobs.h"
#include "WindowLib/ClearCanvasDraw.h"
#include "WindowLib/MenuBar.h"
#include "LogicimWindowTick.h"
#include "LogicimTestPane.h"
#include "LogicimApp.h"
#include "BaseLib/ThreadRole.h"


THREAD_NAME(LogicimJobs);	//The threads a KiCad import lays its circuits out on, gcLogicimJobs.


//The threads a KiCad import lays its boards' circuits out on, one for each the hardware runs at once.  They touch no
//object: a circuit being laid out is plain data of the import's own (KicadImporterLib's CKicadSchemBoardImporter).
THREAD_ROLE(LogicimJobs);
static CWorkerThreadJobs	gcLogicimJobs;


//////////////////////////////////////////////////////////////////////////
//
// Before it is set up.
//
//////////////////////////////////////////////////////////////////////////
//noinspection MemberNotInitialised: Setup inits mcComponentInput, and mbInputs says whether it has.
void CLogicimApp::Init(void)
{
	PreInit();

	memset(&msData, 0, sizeof(SLogicimWindowData));
	mbValid = false;
	mbInputs = false;

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
// The window and its content.  The devices are described by the XML in
// szInputDirectory; pcNativeInput (the platform's keyboard and mouse) is
// added to them.  Run fails if anything here did.
// Call it once the app is in the root, so that what is made here is
// built under the root rather than as an unrooted graph.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::Setup(CNativeWindowFactory* pcNativeFactory, CNativeInput* pcNativeInput, const char* szInputDirectory)
{
	Ptr<CLogicimWindowTick>	pTick;
	Ptr<CClearCanvasDraw>	pBackground;

	pTick = OTMalloc<CLogicimWindowTick>(&msData);
	if (getenv("LOGICIM_SNAPSHOT") != NULL)
	{
		pTick->SetSnapshot(getenv("LOGICIM_SNAPSHOT"), (getenv("LOGICIM_SNAPSHOT_TICKS") != NULL) ? atoi(getenv("LOGICIM_SNAPSHOT_TICKS")) : 60);
	}
	pBackground = OTMalloc<CClearCanvasDraw>(0);  //Coloured once the content has made the theme.
	OTMallocHeld<CWindow>(mpWindow, "LogiCim", pcNativeFactory, pTick, pBackground, CFT_RGBX, CCO_BGR, CRGB_24bit, ARGB_8bit);

	//Only what changed is drawn.  LOGICIM_VERIFY_REDRAW checks every partial paint against drawing all of the window and
	//logs where they differ, for finding a component that changes without being invalidated.
	mpWindow->SetPartialRedraw(true);
	mpWindow->SetVerifyRedraw(getenv("LOGICIM_VERIFY_REDRAW") != NULL);

	OTMallocHeld<CLogicimWindowContent>(mpContent);
	mbValid = mpContent->Setup(mpWindow, &msData, "Resources/InterVariable.ttf", "Resources/Icons", "Resources/PropagationTimes.csv", "Resources/Fonts");
	if (mbValid)
	{
		mpContent->GetLogicimCircuit()->SetJobs(&gcLogicimJobs);
		pBackground->SetColour(mpContent->GetTheme()->GetColour(TC_Panel));
		OTMallocHeld<CInput>(mpInput, (CNativeInput*)NULL);
		mbValid = mpInput->Read((char*)szInputDirectory);
		mpInput->AddNativeInput(pcNativeInput);
		OTMallocHeld<CWindowInputSource>(mpInputSource, mpInput);
		mcComponentInput.Init(&mpInputSource, &mpWindow);
		mbInputs = true;
		mcComponentInput.AddKeyboards();
		mcComponentInput.AddMice();
		mpContent->AddKeyContexts(&mcComponentInput);  //Over the circuit, before keys there are read or bound.
		mpContent->ReadKeymap();  //The keys the user changed, before they're bound.
		mpWindow->GetCommands()->BindKeys(&mcComponentInput);  //LogiCim's keys, Control+Alt+Z and so on.
		mpWindow->SetComponentInput(&mcComponentInput);
		mpWindow->SetWindowSize(1280, 800);
		mpContent->ReadSettings();  //Where the user last loaded and imported from, and the recent projects.
		if (getenv("LOGICIM_IMPORT") != NULL)
		{
			mpContent->SetStartupImport(getenv("LOGICIM_IMPORT"));
		}
	}
	return mbValid;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::Class(void)
{
	Transient();  //The UI is built by code: never saved.
	U_Unknown(SLogicimWindowData, msData);
	M_Pointer(mpWindow);
	M_Pointer(mpContent);
	M_Pointer(mpInput);
	M_Pointer(mpInputSource);
	U_Unknown(CComponentInput, mcComponentInput);
	U_Bool(mbValid);
	U_Bool(mbInputs);
}


//////////////////////////////////////////////////////////////////////////
//
// Only this object's own members: the window, its content and the input
// may already be freed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::Free(void)
{
	if (mbInputs)
	{
		mcComponentInput.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the window until it is closed (if Init worked), then takes the
// component input out of the window.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::Run(void)
{
	if (mbValid)
	{
		mpWindow->Show();

		//The window and its tool windows are kept for next time.
		mpContent->SaveLayout();
	}

	if (mbInputs)
	{
		mpWindow->SetComponentInput(NULL);
	}
	return mbValid;
}


//////////////////////////////////////////////////////////////////////////
//
// The logger, types, memory and objects LogiCim runs with, and the
// threads a KiCad import's circuits are laid out on (gcLogicimJobs).
//
//////////////////////////////////////////////////////////////////////////
void InitLogicimGlobals(void)
{
	gcLogger.Init();
	TypesInit();
	TypeConverterInit();
	MemoryInit();
	DataIOInit();
	NumberInit();
	ObjectsInit();
	gcLogicimJobs.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void KillLogicimGlobals(void)
{
	ObjectsFlush();
	ObjectsKill();
	gcLogicimJobs.Kill();
	NumberKill();
	DataIOKill();
	MemoryKill();
	TypeConverterKill();
	TypesKill();
	gcLogger.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The comma separated steps of a scripted check (Checks/LogicimChecks.py),
// run once the window is set up but not shown, each printing what is
// checked.  False if a step isn't known.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::Check(const char* szSteps)
{
	CChars		szAll;
	CArrayChars	aszSteps;
	size		i;
	bool		bResult;

	szAll.Init(szSteps);
	aszSteps.Init();
	szAll.Split(&aszSteps, ',');
	bResult = true;
	for (i = 0; bResult && (i < aszSteps.NumElements()); i++)
	{
		bResult = CheckStep(aszSteps.Get(i)->Text());
	}
	aszSteps.Kill();
	szAll.Kill();
	fflush(stdout);
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// commands: every command, its keys and whether the keyboard gives them.
// menus: each menu's items and their commands.  buttons: how many of the
// tool buttons run a command.  command:<name> runs one.  zoom: the
// circuit's zoom.  place: where the editor is (the circuit simulated and
// the path into it); showplace:<circuit>:<path> goes there (the path
// empty for the top).  simtree: the Simulation pane's tree, a line a node
// indented by its depth, "+" before an open one and "*" after the one
// selected; simactivate:<path> double clicks the node of that instance.
// subcircuits: the Subcircuits pane's tree, as simtree; subselect:<n>
// clicks its nth node (from 0, open or not).  history: the places Back
// and Forward go to, the next first.  tabs: each tab's title and place,
// the one edited marked; newtab:<circuit>:<path> opens a place in a new tab;
// activatetab:<n> and closetab:<n> do to tab n (from 0) what clicking it
// and its close cross do.  goto:<tab>:<pattern> prints what Go To's tab
// (0 Components, 1 Nets, 2 Subcircuits) finds; gotopick:<tab>:<pattern>:
// <n> goes to its nth result (from 0).  message: the status bar's
// message.
// keys:<context>:<keys> says which command those keys
// run there, a Global one if the context has none.
//
// rename:<subcircuit>:<name> renames a subcircuit as Rename Subcircuit's
// OK does, or says why it can't.  newsubcircuit:<name> makes one as New
// Subcircuit's OK does.  removefile:<file> takes one the project includes
// out of it as Remove Included File does.  renametarget:focus says which
// subcircuit Rename Subcircuit (Shift+F6) renames now,
// renametarget:subcircuits:<n> which the Subcircuits tree's menu opened
// on its nth node renames, and renametarget:tab:<n> which tab n's menu's
// does.  focus:subcircuits and focus:canvas give the keys to the tree or
// the tab edited's canvas.
//
// canvasmenu:<x>:<y> says what the canvas's menu has at a grid point, and
// does the first of it.
//
// load:<file>, save:<file> and import:<file> do what Load Project, Save
// Project and Import KiCad Schematic do with the file chosen, and new
// what New Project does (without asking to save the changes).
// faults: what Check for Faults lists, as simtree; faulttree: what's listed
// now; faultselect:<n> clicks its
// nth node (from 0), and markfault:<mark>:<text> marks the fault chosen so (see
// MarkFaultStep).  checkfolder:<folder>:<file> does what Check Folder for
// Faults does with the folder and the text file chosen.
// convertagain and convertfolder:<folder> do what Convert Again from KiCad
// and Convert Folder Again from KiCad, with the folder chosen, do.
// cancelimport:<file> is import: with its dialog's Cancel clicked.  files:
// the project's file and where each of those opens.  modified: whether
// the project has changes.  close: whether the close button (and File,
// Exit) closes LogiCim at once or asks to save first.
//
// recent: File, Recent Projects' items.  openrecent:<n> loads the nth (1
// the latest) as its item does, and clearrecent does what Clear Recent
// Projects does.
//
// keymap does on Settings' Keymap what LOGICIM_KEYMAP_EDITS says (see
// CKeymapPage::ApplyEdits) and then OK.  chooser does with the component
// chooser's shortcut what LOGICIM_CHOOSER_EDITS says (see
// CLogicimComponentChooser::ApplyEdits) and then closes it.
//
// panes: each dock pane and whether it's shown.  hide:<pane> and
// show:<pane> hide and show one, savelayout writes the layout as LogiCim
// does as it closes, and resetlayout does Window, Reset Window Layout.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::CheckStep(const char* szStep)
{
	size			uiWithCommand;
	size			uiWithout;
	Ptr<CDockPane>	pPane;

	if (StringCompare(szStep, "commands") == 0)
	{
		PrintCommands();
	}
	else if (StringCompare(szStep, "menus") == 0)
	{
		PrintMenus();
	}
	else if (StringCompare(szStep, "buttons") == 0)
	{
		uiWithCommand = 0;
		uiWithout = 0;
		CountButtons(mpWindow->GetContainer(), &uiWithCommand, &uiWithout);
		printf("Buttons: %d with a command, %d without\n", (int)uiWithCommand, (int)uiWithout);
	}
	else if (strncmp(szStep, "command:", 8) == 0)
	{
		printf("Command %s: %s\n", &szStep[8], mpWindow->GetCommands()->Run(&szStep[8]) ? "run" : "not run");
	}
	else if (StringCompare(szStep, "place") == 0)
	{
		PrintPlace();
	}
	else if (strncmp(szStep, "showplace:", 10) == 0)
	{
		ShowPlace(&szStep[10]);
	}
	else if (StringCompare(szStep, "simtree") == 0)
	{
		PrintTree("Simulation", mpContent->GetSimulationTree());
	}
	else if (strncmp(szStep, "goto:", 5) == 0)
	{
		GoToStep(&szStep[5], false);
	}
	else if (strncmp(szStep, "gotopick:", 9) == 0)
	{
		GoToStep(&szStep[9], true);
	}
	else if (StringCompare(szStep, "message") == 0)
	{
		printf("Message: %s\n", mpContent->GetMessage());
	}
	else if (StringCompare(szStep, "tabs") == 0)
	{
		PrintTabs();
	}
	else if (strncmp(szStep, "newtab:", 7) == 0)
	{
		NewTab(&szStep[7]);
	}
	else if (strncmp(szStep, "activatetab:", 12) == 0)
	{
		mpContent->GetDock()->Activate(mpContent->GetTabPane((size)atoi(&szStep[12])));
		printf("Activated tab %s\n", &szStep[12]);
	}
	else if (strncmp(szStep, "closetab:", 9) == 0)
	{
		printf("Close tab %s: %s\n", &szStep[9], mpContent->GetDock()->Close(mpContent->GetTabPane((size)atoi(&szStep[9]))) ? "closed" : "kept");
	}
	else if (StringCompare(szStep, "history") == 0)
	{
		PrintHistory();
	}
	else if (StringCompare(szStep, "faults") == 0)
	{
		mpContent->CheckForFaults();
		PrintTree("Faults", mpContent->GetFaultTree());
	}
	else if (StringCompare(szStep, "faulttree") == 0)
	{
		PrintTree("Faults", mpContent->GetFaultTree());
	}
	else if (strncmp(szStep, "faultselect:", 12) == 0)
	{
		printf("Fault node %s: %s\n", &szStep[12], SelectTreeNode(mpContent->GetFaultTree(), &szStep[12]) ? "selected" : "none");
	}
	else if (strncmp(szStep, "markfault:", 10) == 0)
	{
		MarkFaultStep(&szStep[10]);
	}
	else if (strncmp(szStep, "checkfolder:", 12) == 0)
	{
		CheckFolderStep(&szStep[12]);
	}
	else if (StringCompare(szStep, "subcircuits") == 0)
	{
		PrintTree("Subcircuits", mpContent->GetSubcircuitTree());
	}
	else if (strncmp(szStep, "subselect:", 10) == 0)
	{
		printf("Subcircuits node %s: %s\n", &szStep[10], SelectTreeNode(mpContent->GetSubcircuitTree(), &szStep[10]) ? "selected" : "none");
	}
	else if (strncmp(szStep, "simactivate:", 12) == 0)
	{
		printf("Simulation node %s: %s\n", &szStep[12], mpContent->ActivateSimulationNode(&szStep[12]) ? "activated" : "none");
	}
	else if (strncmp(szStep, "keys:", 5) == 0)
	{
		PrintKeysCommand(&szStep[5]);
	}
	else if (strncmp(szStep, "rename:", 7) == 0)
	{
		RenameStep(&szStep[7]);
	}
	else if (strncmp(szStep, "addfile:", 8) == 0)
	{
		AddFileStep(&szStep[8]);
	}
	else if (strncmp(szStep, "movetofile:", 11) == 0)
	{
		MoveToFileStep(&szStep[11]);
	}
	else if (strncmp(szStep, "removefile:", 11) == 0)
	{
		RemoveFileStep(&szStep[11]);
	}
	else if (strncmp(szStep, "newsubcircuit:", 14) == 0)
	{
		NewSubcircuitStep(&szStep[14]);
	}
	else if (strncmp(szStep, "renametarget:", 13) == 0)
	{
		PrintRenameTarget(&szStep[13]);
	}
	else if (strncmp(szStep, "canvasmenu:", 11) == 0)
	{
		CanvasMenuStep(&szStep[11]);
	}
	else if (strncmp(szStep, "focus:", 6) == 0)
	{
		printf("Focus %s: %s\n", &szStep[6], mpContent->FocusPart(&szStep[6]) ? "given" : "not given");
	}
	else if (StringCompare(szStep, "zoom") == 0)
	{
		printf("Zoom: %.2f\n", mpContent->GetZoom());
	}
	else if (StringCompare(szStep, "modified") == 0)
	{
		printf("Modified: %s\n", mpContent->GetLogicimCircuit()->IsModified() ? "yes" : "no");
	}
	else if (StringCompare(szStep, "title") == 0)
	{
		printf("Title: %s\n", mpWindow->GetWindowTitle());
	}
	else if (StringCompare(szStep, "panes") == 0)
	{
		PrintPanes();
	}
	else if ((strncmp(szStep, "hide:", 5) == 0) || (strncmp(szStep, "show:", 5) == 0))
	{
		pPane = mpContent->GetDock()->GetPane(&szStep[5]);
		if (pPane.IsNull())
		{
			printf("No pane [%s]\n", &szStep[5]);
			return false;
		}
		if (szStep[0] == 'h')
		{
			mpContent->GetDock()->Hide(pPane);
		}
		else
		{
			mpContent->GetDock()->Show(pPane);
		}
		printf("%s %s\n", (szStep[0] == 'h') ? "Hid" : "Showed", &szStep[5]);
	}
	else if (StringCompare(szStep, "keymap") == 0)
	{
		//The edits are LOGICIM_KEYMAP_EDITS's, as keys have commas ("Control+Shift+F, H") and the steps are separated by them.
		printf("Keymap: %s\n", mpContent->ApplyKeymapEdits((getenv("LOGICIM_KEYMAP_EDITS") != NULL) ? getenv("LOGICIM_KEYMAP_EDITS") : "") ? "kept" : "not kept");
	}
	else if (StringCompare(szStep, "chooser") == 0)
	{
		printf("Chooser: %s\n", mpContent->ApplyChooserEdits((getenv("LOGICIM_CHOOSER_EDITS") != NULL) ? getenv("LOGICIM_CHOOSER_EDITS") : "") ? "closed" : "not shown");
	}
	else if (StringCompare(szStep, "savelayout") == 0)
	{
		printf("Layout: %s\n", mpContent->SaveLayout() ? "saved" : "not saved");
	}
	else if (StringCompare(szStep, "resetlayout") == 0)
	{
		mpContent->ResetLayout();
		printf("Layout reset\n");
	}
	else if (StringCompare(szStep, "close") == 0)
	{
		//The question is posted for the next tick; a scripted run can't answer it, so it isn't asked.
		printf("Close: %s\n", mpWindow->ApproveClose() ? "closes" : "asks to save");
		mpWindow->CancelPosted(&mpContent);
	}
	else if (StringCompare(szStep, "new") == 0)
	{
		printf("New project: %s\n", mpContent->NewProject() ? "made" : "not made");
	}
	else if (strncmp(szStep, "load:", 5) == 0)
	{
		printf("Load %s: %s\n", &szStep[5], mpContent->LoadProject(&szStep[5]) ? "loaded" : "not loaded");
	}
	else if (strncmp(szStep, "save:", 5) == 0)
	{
		printf("Save %s: %s\n", &szStep[5], mpContent->SaveProject(&szStep[5]) ? "saved" : "not saved");
	}
	else if (strncmp(szStep, "import:", 7) == 0)
	{
		printf("Import %s: %s\n", &szStep[7], mpContent->ImportChosenKicadSchematic(&szStep[7]) ? "imported" : "not imported");
	}
	else if (strncmp(szStep, "cancelimport:", 13) == 0)
	{
		printf("Cancelled import %s: %s\n", &szStep[13], mpContent->ImportChosenKicadSchematic(&szStep[13], true) ? "imported" : "not imported");
	}
	else if (StringCompare(szStep, "convertagain") == 0)
	{
		printf("Convert again: %s\n", mpContent->ConvertAgain() ? "converted" : "not converted");
	}
	else if (strncmp(szStep, "convertfolder:", 14) == 0)
	{
		printf("Convert folder %s: %s\n", &szStep[14], mpContent->ConvertFolder(&szStep[14]) ? "converted" : "none converted");
	}
	else if (StringCompare(szStep, "files") == 0)
	{
		printf("Project file: [%s]\n", mpContent->GetLogicimCircuit()->GetFilename());
		printf("Load Project opens: [%s]\n", mpContent->GetProjectDialogStart(false));
		printf("Save Project opens: [%s]\n", mpContent->GetProjectDialogStart(true));
		printf("Import KiCad Schematic opens: [%s]\n", mpContent->GetSettings()->GetKicadImport());
	}
	else if (StringCompare(szStep, "recent") == 0)
	{
		PrintRecent();
	}
	else if (strncmp(szStep, "openrecent:", 11) == 0)
	{
		printf("Open recent %s: %s\n", &szStep[11], mpContent->OpenRecentProject((size)(atoi(&szStep[11]) - 1)) ? "loaded" : "not loaded");
	}
	else if (StringCompare(szStep, "clearrecent") == 0)
	{
		mpContent->ClearRecentProjects();
		printf("Recent projects cleared\n");
	}
	else if (!TestStep(szStep))
	{
		printf("Unknown check step [%s]\n", szStep);
		return false;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The steps of the Tests tool window: "tests" prints it, and "finishtest" ticks
// until the test that a command began has run.  False if it isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::TestStep(const char* szStep)
{
	Ptr<CLogicimTestPane>	pPane;
	CChars					szReason;
	bool					bDone;

	pPane = mpContent->GetTestPane();
	szReason.Init();
	//noinspection HelperBypassed: compares check steps, not paths, which IsSamePath compares as the system does.
	if (StringCompare(szStep, "tests") == 0)
	{
		PrintTests();
	}
	else if (StringCompare(szStep, "finishtest") == 0)
	{
		while (mpContent->TickTest())
		{
		}
		printf("Test: %s\n", pPane->GetMessage());
	}
	else if (strncmp(szStep, "test:", 5) == 0)
	{
		printf("Test %s: %s\n", &szStep[5], pPane->SelectTest(&szStep[5]) ? "selected" : "none");
	}
	else if (strncmp(szStep, "newtest:", 8) == 0)
	{
		bDone = pPane->NewTest(&szStep[8], &szReason);
		printf("New test %s: %s\n", &szStep[8], bDone ? "added" : szReason.Text());
	}
	else if (strncmp(szStep, "renametest:", 11) == 0)
	{
		bDone = pPane->RenameTest(&szStep[11], &szReason);
		printf("Rename test %s: %s\n", &szStep[11], bDone ? "renamed" : szReason.Text());
	}
	else if (strncmp(szStep, "testcell:", 9) == 0)
	{
		TestCellStep(pPane->GetTable(), &szStep[9]);
	}
	else if (strncmp(szStep, "testpart:", 9) == 0)
	{
		TestCellStep(pPane->GetPartsTable(), &szStep[9]);
	}
	else if (strncmp(szStep, "testcolumn:", 11) == 0)
	{
		TestColumnStep(&szStep[11]);
	}
	else if (strncmp(szStep, "testfolder:", 11) == 0)
	{
		TestFolderStep(&szStep[11]);
	}
	else
	{
		szReason.Kill();
		return false;
	}
	szReason.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <row>:<column>, both from 0, selected; or with :<text> after it,
// typed into the cell and Enter pressed.  The table is the test's or its
// parts'.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::TestCellStep(Ptr<CTable> pTable, const char* szStep)
{
	CArrayChars		aszParts;
	bool			bResult;

	aszParts.Init();
	aszParts.Split(szStep, ':');
	bResult = pTable.IsNotNull() && (aszParts.NumElements() >= 2) && pTable->SelectCell(atoi(aszParts.GetText(0)), atoi(aszParts.GetText(1)));
	if (bResult && (aszParts.NumElements() == 3))
	{
		bResult = pTable->BeginEdit(aszParts.GetText(2)) && pTable->EndEdit(true);
	}
	printf("Test cell %s: %s\n", szStep, bResult ? "done" : "not done");
	aszParts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is new:<pins>:<volts>, or change:<pins>:<volts> for the selected one.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::TestColumnStep(const char* szStep)
{
	CArrayChars	aszParts;
	CChars		szReason;
	bool		bDone;

	aszParts.Init();
	aszParts.Split(szStep, ':');
	szReason.Init();
	bDone = (aszParts.NumElements() == 3) && mpContent->GetTestPane()->SetColumn(aszParts.Get(0)->Equals("new"), aszParts.GetText(1), aszParts.GetText(2), &szReason);
	printf("Test column %s: %s\n", szStep, bDone ? "done" : szReason.Text());
	szReason.Kill();
	aszParts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <folder>:<file>, how the folder's tests went written to the file
// as Run Folder's Tests does.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::TestFolderStep(const char* szStep)
{
	CArrayChars	aszParts;
	bool		bWritten;

	aszParts.Init();
	aszParts.Split(szStep, ':');
	bWritten = (aszParts.NumElements() == 2) && mpContent->RunFolderTests(aszParts.GetText(0), aszParts.GetText(1));
	printf("Test folder %s: %s\n", szStep, bWritten ? "written" : "not written");
	aszParts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The test shown: its name, its columns' pins, its table as it's seen, the
// selected cell and the message under it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintTests(void)
{
	Ptr<CLogicimTestPane>	pPane;
	Ptr<CTable>				pTable;
	int32					i;
	int32					j;

	pPane = mpContent->GetTestPane();
	pTable = pPane->GetTable();
	printf("Test shown: %s\n", pPane->HasTest() ? pPane->GetTest()->szName.Text() : "none");
	for (i = 0; pPane->GetPartsTable().IsNotNull() && (i < pPane->GetPartsTable()->NumRows()); i++)
	{
		printf("Test part: [%s] [%s] [%s]\n", pPane->GetPartsTable()->GetCellText(i, 0), pPane->GetPartsTable()->GetCellText(i, 1), pPane->GetPartsTable()->GetCellText(i, 2));
	}
	if (pTable.IsNotNull())
	{
		printf("Test columns: %d, rows: %d, selected: %d %d\n", (int)pTable->NumColumns(), (int)pTable->NumRows(), (int)pTable->GetSelectedRow(), (int)pTable->GetSelectedColumn());
		printf("Test pins:");
		for (i = 0; i < (int32)pPane->GetTest()->asColumns.NumElements(); i++)
		{
			printf(" [%s]", pPane->GetTest()->asColumns.Get((size)i)->szPins.Text());
		}
		printf("\n");
		for (i = 0; i < pTable->NumRows(); i++)
		{
			printf("Test row:");
			for (j = 0; j < pTable->NumColumns(); j++)
			{
				printf(" [%s]", pTable->GetShownText(i, j));
			}
			printf("\n");
		}
	}
	printf("Test message: %s\n", pPane->GetMessage());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintCommands(void)
{
	Ptr<CCommandSet>	pCommands;
	Ptr<CCommand>		pCommand;
	size				i;
	const char*			szContext;

	pCommands = mpWindow->GetCommands();
	printf("Commands: %d\n", (int)pCommands->NumCommands());
	for (i = 0; i < pCommands->NumCommands(); i++)
	{
		pCommand = pCommands->GetCommand(i);
		if (StrEmpty(pCommand->GetKeys()))
		{
			printf("Command: %s\n", pCommand->GetName());
		}
		else
		{
			printf("Command: %s [%s", pCommand->GetName(), pCommand->GetKeys());
			szContext = pCommand->HasKeys(pCommand->GetKeys(), COMPONENT_INPUT_GLOBAL_CONTEXT) ? COMPONENT_INPUT_GLOBAL_CONTEXT : pCommand->GetKeysContext(0);  //A menu's keys: its Global keys, else its first.
			if (StringCompare(szContext, COMPONENT_INPUT_GLOBAL_CONTEXT) != 0)
			{
				printf(" (%s)", szContext);
			}
			printf("] %s\n", mcComponentInput.IsBound(pCommand->GetKeys(), szContext) ? "bound" : "NOT BOUND");
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintTree(const char* szName, Ptr<CTreeContainer> pTree)
{
	int32	iNode;
	CChars	szText;

	printf("%s tree: %d\n", szName, (int)pTree->NumNodes());
	for (iNode = 0; iNode < pTree->NumNodes(); iNode++)
	{
		szText.Init();
		pTree->GetNodeText(iNode, &szText);
		printf("%s node: %*s%s%s%s\n", szName, (int)pTree->GetNodeDepth(iNode) * 2, "", pTree->IsExpanded(iNode) ? "+" : "", szText.Text(), (pTree->GetSelectedNode() == iNode) ? " *" : "");
		szText.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <subcircuit>:<name>, the name after the first colon.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::RenameStep(const char* szStep)
{
	const char*	szColon;
	CChars		szTypeName;
	CChars		szReason;

	szColon = strchr(szStep, ':');
	if (szColon == NULL)
	{
		printf("Rename %s: no new name\n", szStep);
		return;
	}
	szTypeName.Init(szStep, 0, (size)(szColon - szStep));
	szReason.Init();
	if (mpContent->RenameSubcircuit(szTypeName.Text(), &szColon[1], &szReason))
	{
		printf("Rename %s to %s: renamed\n", szTypeName.Text(), &szColon[1]);
	}
	else
	{
		printf("Rename %s to %s: %s\n", szTypeName.Text(), &szColon[1], szReason.Text());
	}
	szReason.Kill();
	szTypeName.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Add Subcircuit from File of the file szStep.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::AddFileStep(const char* szStep)
{
	CChars	szReason;
	bool	bAdded;

	szReason.Init();
	bAdded = mpContent->AddSubcircuitFromFile(szStep, &szReason);
	printf("Add file %s: %s\n", szStep, bAdded ? "added" : szReason.Text());
	szReason.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <mark>:<text>, given to the fault faultselect chose as the Check
// menu's commands do.  Recorded, Not a fault, or empty to take it away.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::MarkFaultStep(const char* szStep)
{
	const char*	szColon;
	CChars		szMark;
	EFaultMark	eMark;

	szColon = strchr(szStep, ':');
	if (szColon == NULL)
	{
		printf("Mark fault %s: no text\n", szStep);
		return;
	}
	szMark.Init(szStep, 0, (size)(szColon - szStep));
	eMark = szMark.Equals(GetFaultMarkName(FM_Recorded)) ? FM_Recorded : (szMark.Equals(GetFaultMarkName(FM_NotAFault)) ? FM_NotAFault : FM_None);
	printf("Mark fault %s: %s\n", szStep, mpContent->MarkFault(eMark, &szColon[1]) ? "marked" : "not marked");
	szMark.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <x>:<y>, where the canvas's menu opens.  Its first item is
// clicked.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::CanvasMenuStep(const char* szStep)
{
	Ptr<CMenuContainer>	pMenu;
	const char*			szColon;
	size				i;

	szColon = strchr(szStep, ':');
	mpContent->PrepareCanvasMenu(SFloat64Vec2(atof(szStep), (szColon != NULL) ? atof(&szColon[1]) : 0.0));
	pMenu = mpContent->GetCanvasMenu();
	printf("Canvas menu at %s:", szStep);
	for (i = 0; i < pMenu->NumItems(); i++)
	{
		printf(" [%s]", pMenu->GetItem(i)->GetText());
	}
	printf("\n");
	if (pMenu->NumItems() > 0)
	{
		pMenu->Click(pMenu->GetItem(0));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <folder>:<file>, the folder's faults written to the file as Check
// Folder for Faults does.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::CheckFolderStep(const char* szStep)
{
	const char*	szColon;
	CChars		szFolder;

	szColon = strchr(szStep, ':');
	if (szColon == NULL)
	{
		printf("Check folder %s: no file\n", szStep);
		return;
	}
	szFolder.Init(szStep, 0, (size)(szColon - szStep));
	printf("Check folder %s: %s\n", szFolder.Text(), mpContent->CheckFolder(szFolder.Text(), &szColon[1]) ? "written" : "not written");
	szFolder.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <subcircuit>:<file>, moved to it as Move Subcircuit to its Own
// File does.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: a step of two names as RenameStep is, whose words for each result are its own.
void CLogicimApp::MoveToFileStep(const char* szStep)
{
	const char*	szColon;
	CChars		szKey;
	CChars		szReason;
	bool		bMoved;

	szColon = strchr(szStep, ':');
	if (szColon == NULL)
	{
		printf("Move %s: no file\n", szStep);
		return;
	}
	szKey.Init(szStep, 0, (size)(szColon - szStep));
	szReason.Init();
	bMoved = mpContent->MoveSubcircuitToFile(szKey.Text(), &szColon[1], &szReason);
	printf("Move %s to %s: %s\n", szKey.Text(), &szColon[1], bMoved ? "moved" : szReason.Text());
	szReason.Kill();
	szKey.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is the file, taken out of the project as Remove Included File does
// from its main circuit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::RemoveFileStep(const char* szStep)
{
	CCircuitViews*	pcCircuits;
	SProjectFile*	psFile;
	CChars			szPath;

	GetFullPath(&szPath, szStep);
	pcCircuits = mpContent->GetLogicimCircuit()->GetEditor()->GetCircuits();
	psFile = pcCircuits->FindFile(szPath.Text());
	printf("Remove file %s: %s\n", szStep, ((psFile != NULL) && mpContent->RemoveInclude(pcCircuits->GetMain(psFile)->GetKey())) ? "removed" : "not removed");
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is the new subcircuit's name.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::NewSubcircuitStep(const char* szStep)
{
	CChars	szReason;

	szReason.Init();
	if (mpContent->NewSubcircuit(szStep, &szReason))
	{
		printf("New subcircuit %s: made\n", szStep);
	}
	else
	{
		printf("New subcircuit %s: %s\n", szStep, szReason.Text());
	}
	szReason.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is focus, subcircuits:<n> or tab:<n>.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintRenameTarget(const char* szStep)
{
	CChars				szTarget;
	ELogicimRenameFrom	eFrom;
	size				uiTab;

	if (strncmp(szStep, "subcircuits:", 12) == 0)
	{
		mpContent->SetSubcircuitMenuNode((int32)atoi(&szStep[12]));
		eFrom = LRF_SubcircuitMenu;
	}
	else if (strncmp(szStep, "tab:", 4) == 0)
	{
		uiTab = (size)atoi(&szStep[4]);
		if (uiTab >= mpContent->NumTabs())
		{
			printf("Rename target %s: no tab\n", szStep);
			return;
		}
		mpContent->GetDock()->GetState()->SetMenuPane(mpContent->GetTabPane(uiTab));
		eFrom = LRF_TabMenu;
	}
	else
	{
		eFrom = LRF_Focus;
	}
	szTarget.Init();
	if (mpContent->GetRenameTarget(eFrom, &szTarget))
	{
		printf("Rename target %s: %s\n", szStep, szTarget.Text());
	}
	else
	{
		printf("Rename target %s: none\n", szStep);
	}
	szTarget.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The node numbered szNode selected, as a click would.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimApp::SelectTreeNode(Ptr<CTreeContainer> pTree, const char* szNode)
{
	int32	iNode;

	iNode = (int32)atoi(szNode);
	return (iNode >= 0) && (iNode < pTree->NumNodes()) && pTree->SelectNode(iNode);
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <tab>:<pattern>, or with bPick <tab>:<pattern>:<n>.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::GoToStep(const char* szStep, bool bPick)
{
	CGoToItems		cItems;
	CChars			szPattern;
	const char*		szColon;
	const char*		szEnd;
	size			uiTab;
	size			uiPick;
	size			i;
	SGoToItem*		psItem;

	uiTab = (size)atoi(szStep);
	szColon = strchr(szStep, ':');
	szColon = (szColon != NULL) ? &szColon[1] : "";
	szEnd = bPick ? strrchr(szColon, ':') : NULL;
	szPattern.Init();
	szPattern.Append(szColon, (szEnd != NULL) ? (szEnd - szColon) : strlen(szColon));
	uiPick = (szEnd != NULL) ? (size)atoi(&szEnd[1]) : 0;

	cItems.Init();
	mpContent->SearchGoTo(uiTab, szPattern.Text(), &cItems);
	if (!bPick)
	{
		printf("Go to %d [%s]: %d\n", (int)uiTab, szPattern.Text(), (int)cItems.NumItems());
		for (i = 0; i < cItems.NumItems(); i++)
		{
			psItem = cItems.Get(i);
			printf("Go to result: %s [%s]\n", psItem->szName.Text(), psItem->szLocation.Text());
		}
	}
	else
	{
		psItem = (uiPick < cItems.NumItems()) ? cItems.Get(uiPick) : NULL;
		printf("Go to %d [%s] %d: %s\n", (int)uiTab, szPattern.Text(), (int)uiPick, mpContent->GoToTarget(mpContent->GetGoToTarget(psItem)) ? "gone to" : "none");
	}
	cItems.Kill();
	szPattern.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintTabs(void)
{
	size			i;
	SCircuitPlace	sPlace;
	CChars			szPlace;

	printf("Tabs: %d\n", (int)mpContent->NumTabs());
	for (i = 0; i < mpContent->NumTabs(); i++)
	{
		sPlace.Init();
		szPlace.Init();
		mpContent->GetTabPlace(i, &sPlace);
		sPlace.Print(&szPlace);
		printf("Tab %d: %s [%s]%s\n", (int)i, mpContent->GetTabPane(i)->GetTitle(), szPlace.Text(), (i == mpContent->GetActiveTab()) ? " *" : "");
		szPlace.Kill();
		sPlace.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <circuit>:<path>, as showplace's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::NewTab(const char* szStep)
{
	SCircuitPlace	sPlace;

	ReadPlaceStep(szStep, &sPlace);
	mpContent->OpenInNewTab(&sPlace);
	printf("New tab %s\n", szStep);
	sPlace.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A place from <circuit>:<path>, the circuit's name can have colons;
// psDest isn't initialised.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::ReadPlaceStep(const char* szStep, SCircuitPlace* psDest)
{
	CChars		szCircuit;
	const char*	szColon;

	szColon = strrchr(szStep, ':');
	szCircuit.Init();
	szCircuit.Append(szStep, (szColon != NULL) ? (szColon - szStep) : strlen(szStep));
	psDest->Init(szCircuit.Text(), (szColon != NULL) ? &szColon[1] : NULL);
	szCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintHistory(void)
{
	CChars	szBack;
	CChars	szForward;

	szBack.Init();
	szForward.Init();
	mpContent->GetHistory()->Print(true, &szBack);
	mpContent->GetHistory()->Print(false, &szForward);
	printf("History: back [%s] forward [%s]\n", szBack.Text(), szForward.Text());
	szForward.Kill();
	szBack.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintPlace(void)
{
	SCircuitPlace	sPlace;
	CChars			sz;

	sPlace.Init();
	mpContent->GetPlace(&sPlace);
	sz.Init();
	sPlace.Print(&sz);
	printf("Place: %s (%s)\n", sz.Text(), mpContent->GetLogicimCircuit()->GetEditor()->GetCircuit()->GetTypeName());
	sz.Kill();
	sPlace.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <circuit>:<path> (see ReadPlaceStep).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::ShowPlace(const char* szStep)
{
	SCircuitPlace	sPlace;

	ReadPlaceStep(szStep, &sPlace);
	printf("Show place %s: %s\n", szStep, mpContent->ShowPlace(&sPlace) ? "shown" : "gone");
	sPlace.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// szStep is <context>:<keys>.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintKeysCommand(const char* szStep)
{
	CChars			szContext;
	const char*		szColon;
	Ptr<CCommand>	pCommand;

	szColon = strchr(szStep, ':');
	if (szColon == NULL)
	{
		printf("Keys %s: no context\n", szStep);
		return;
	}
	szContext.Init();
	szContext.Append(szStep, szColon - szStep);
	pCommand = mpWindow->GetCommands()->FindKeys(&szColon[1], szContext.Text());
	if (pCommand.IsNull())
	{
		pCommand = mpWindow->GetCommands()->FindKeys(&szColon[1]);
	}
	printf("Keys %s in %s: %s\n", &szColon[1], szContext.Text(), pCommand.IsNull() ? "none" : pCommand->GetName());
	szContext.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The dock's panes in the order they were added: ID, title, and whether
// it's shown.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintPanes(void)
{
	Ptr<CDockManager>	pDock;
	Ptr<CDockPane>		pPane;
	size				i;

	pDock = mpContent->GetDock();
	printf("Panes: %d\n", (int)pDock->NumPanes());
	for (i = 0; i < pDock->NumPanes(); i++)
	{
		pPane = pDock->GetPane(i);
		printf("Pane %s [%s]: %s\n", pPane->GetID(), pPane->GetTitle(), pDock->IsPaneVisible(pPane) ? "shown" : "hidden");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// File, Recent Projects' items, in order.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintRecent(void)
{
	Ptr<CMenuContainer>	pMenu;
	size				i;

	pMenu = mpContent->GetRecentMenu();
	printf("Recent Projects: %d\n", (int)pMenu->NumItems());
	for (i = 0; i < pMenu->NumItems(); i++)
	{
		printf("Recent: [%s]%s\n", pMenu->GetItem(i)->GetText(), pMenu->GetItem(i)->IsEnabled() ? "" : " disabled");
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::PrintMenus(void)
{
	Ptr<CMenuBar>		pBar;
	Ptr<CMenuContainer>	pMenu;
	Ptr<CMenuItem>		pItem;
	size				i;
	size				j;

	pBar = mpContent->GetMenuBar();
	for (i = 0; i < pBar->NumMenus(); i++)
	{
		pMenu = pBar->GetItem(i)->GetMenu();
		printf("Menu %s:", pBar->GetItem(i)->GetCaption());
		for (j = 0; j < pMenu->NumItems(); j++)
		{
			pItem = pMenu->GetItem(j);
			printf(" %s [%s]", pItem->GetText(), pItem->GetCommand().IsNotNull() ? pItem->GetCommand()->GetName() : "none");
		}
		printf("\n");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The buttons in pComponent and its children, but not the menu bar's,
// which open menus.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimApp::CountButtons(Ptr<CComponent> pComponent, size* puiWithCommand, size* puiWithout)
{
	CButton*	pcButton;
	size		i;

	if (pComponent.IsNull())
	{
		return;
	}
	pcButton = dynamic_cast<CButton*>(&pComponent);
	if (pcButton && (dynamic_cast<CMenuBarItem*>(pcButton) == NULL))
	{
		if (pcButton->GetCommand().IsNotNull())
		{
			(*puiWithCommand)++;
		}
		else
		{
			(*puiWithout)++;
		}
	}
	for (i = 0; i < pComponent->NumComponents(); i++)
	{
		CountButtons(pComponent->GetComponent(i), puiWithCommand, puiWithout);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Runs LogiCim on the platform's window factory and input, which must be
// initialised (the app's input reads the devices from the XML in
// szInputDirectory, then adds the native input's).  The app (its window,
// content and input) is held by the root while it runs.  Validating every
// object each time one changes is too slow for the text's glyphs, so
// they're validated once at the end.
//
//////////////////////////////////////////////////////////////////////////
bool RunLogicimApp(CNativeWindowFactory* pcNativeFactory, CNativeInput* pcNativeInput, const char* szInputDirectory)
{
	Ptr<CLogicimApp>	pApp;
	bool				bResult;

	gcObjects.DisableValidation();

	pApp = OTMallocHeldByRoot<CLogicimApp>();
	bResult = pApp->Setup(pcNativeFactory, pcNativeInput, szInputDirectory);
	if (bResult)
	{
		//LOGICIM_CHECK="commands,menus,..." runs the steps (see CLogicimApp::Check) instead of the window.
		bResult = (getenv("LOGICIM_CHECK") != NULL) ? pApp->Check(getenv("LOGICIM_CHECK")) : pApp->Run();
	}
	ORoot()->Remove(pApp);
	pApp = NULL;

	gcObjects.EnableValidation();
	gcObjects.ValidateObjectsConsistency();
	return bResult;
}
