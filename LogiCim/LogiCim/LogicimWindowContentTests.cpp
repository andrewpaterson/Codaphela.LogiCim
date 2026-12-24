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
#include "WindowLib/ProgressDialog.h"
#include "MicroprocessorLib/Voltage.h"
#include "LogicimLib/CircuitTestFiles.h"
#include "LogicimTestPane.h"
#include "LogicimWindowContent.h"
#include "LogicimWindowContentInternal.h"


#define LOGICIM_NEW_TEST_TITLE			"New Test"
#define LOGICIM_RENAME_TEST_TITLE		"Rename Test"
#define LOGICIM_ADD_COLUMN_TITLE		"Add Column"
#define LOGICIM_CHANGE_COLUMN_TITLE		"Change Column"
#define LOGICIM_RUN_FOLDER_TESTS_TITLE	"Run Folder's Tests"

//How many of a simulation's times a tick of the progress dialog runs.
#define LOGICIM_FOLDER_TEST_EVENTS		2000


//The report chooser's Files of Type.
static SFileChooserType gasTestReportTypes[] =
{
	{ "Text Files (*.txt)", "txt" },
	{ "All Files", NULL },
};


//What a memory or programmable logic can hold.
static SFileChooserType gasTestPartTypes[] =
{
	{ "Program Files (*.bin)", "bin" },
	{ "Programmable Logic Files (*.jed)", "jed" },
	{ "All Files", NULL },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddTestCommands(void)
{
	mpTestPane->AddCommands(&mpCommands);
	mpCommands->Add("View.Tests", "Tests", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::ShowTests);
	mpCommands->Add("Test.New", "New Test...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestNewTest)->SetEnabledCheck(&mpTestPane, &CLogicimTestPane::CanHaveTest);
	mpCommands->Add("Test.Rename", "Rename Test...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestRenameTest)->SetEnabledCheck(&mpTestPane, &CLogicimTestPane::HasTest);
	mpCommands->Add("Test.AddColumn", "Add Column...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestAddColumn)->SetEnabledCheck(&mpTestPane, &CLogicimTestPane::HasTest);
	mpCommands->Add("Test.ChangeColumn", "Change Column...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestChangeColumn)->SetEnabledCheck(&mpTestPane, &CLogicimTestPane::HasSelectedColumn);
	mpCommands->Add("Test.BrowsePart", "Browse...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestBrowseTestPart)->SetEnabledCheck(&mpTestPane, &CLogicimTestPane::HasSelectedFilePart);
	mpCommands->Add("Test.RunFolder", "Run Folder's Tests...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestRunFolderTests);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddTestMenu(void)
{
	Ptr<CMenuContainer>	pMenu;

	pMenu = mpMenuBar->CreateMenu("Test");
	pMenu->AddItem(mpCommands->Find("Test.New"));
	pMenu->AddItem(mpCommands->Find("Test.Rename"));
	pMenu->AddItem(mpCommands->Find("Test.Remove"));
	pMenu->AddSeparator();
	mpTestPane->AddMenuItems(pMenu, &mpCommands);
	pMenu->AddSeparator();
	pMenu->AddItem(mpCommands->Find("Test.RunFolder"));
}


void CLogicimWindowContent::ShowTests(void) { ShowToolWindow(LOGICIM_TESTS_PANE); }
Ptr<CLogicimTestPane> CLogicimWindowContent::GetTestPane(void) const { return mpTestPane; }


//////////////////////////////////////////////////////////////////////////
//
// Runs the test on, if one is running, in place of the simulation's own
// running: a test's times are its rows'.  True if it was.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::TickTest(void)
{
	if (!mpTestPane->IsRunning())
	{
		return false;
	}
	mbRunning = false;
	if (mpTestPane->Tick(LOGICIM_TEST_TICK_MILLISECONDS))
	{
		mpWindow->RequestTick(0);
	}
	else
	{
		UpdateInfo();
	}
	mpWindow->RequestPaint();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RequestNewTest(void) { PostDialog(LDG_NewTest); }
void CLogicimWindowContent::RequestRenameTest(void) { PostDialog(LDG_RenameTest); }
void CLogicimWindowContent::RequestAddColumn(void) { PostDialog(LDG_AddTestColumn); }
void CLogicimWindowContent::RequestChangeColumn(void) { PostDialog(LDG_ChangeTestColumn); }
void CLogicimWindowContent::RequestRunFolderTests(void) { PostDialog(LDG_RunFolderTests); }
void CLogicimWindowContent::RequestBrowseTestPart(void) { PostDialog(LDG_BrowseTestPart); }


//////////////////////////////////////////////////////////////////////////
//
// Asks for a new test's name, or another for the one shown.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowTestNameDialog(bool bNew)
{
	CChars	szReason;

	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, bNew ? LOGICIM_NEW_TEST_TITLE : LOGICIM_RENAME_TEST_TITLE);
	mpTestName = mpDialog->AddTextField("Name", bNew ? "" : mpTestPane->GetTest()->szName.Text());
	AddTestReason();
	mpDialog->SetApprover(this, &CLogicimWindowContent::ApproveTest);
	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szReason.Init();
		if (bNew)
		{
			mpTestPane->NewTest(mpTestName->GetText(), &szReason);
			ShowTests();
		}
		else
		{
			mpTestPane->RenameTest(mpTestName->GetText(), &szReason);
		}
		szReason.Kill();
	}
	mpTestReason = NULL;
	mpTestName = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Why what was typed won't do, under it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddTestReason(void)
{
	OTMallocHeld<CLabel>(mpTestReason, mpDialog->GetWindow(), msDialogLook.pcTheme->GetFont(), "");
	mpTestReason->SetAlignment(CSH_Left, CSV_Center);
	mpDialog->AddEditor("", mpTestReason);
}


//////////////////////////////////////////////////////////////////////////
// Whether what was typed will do: a column's pins and volts, or a test's
// name in a dialog that asks for no volts.  If not, why is shown.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ApproveTest(void)
{
	CChars	szReason;
	bool	bResult;

	szReason.Init();
	if (mpTestVolts.IsNotNull())
	{
		bResult = mpTestPane->CheckColumn(mpTestName->GetText(), mpTestVolts->GetText(), &szReason);
	}
	else
	{
		bResult = mpTestPane->CheckNewName(mpTestName->GetText(), &szReason);
	}
	mpTestReason->SetText(szReason.Text());
	szReason.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for a new column's pins, or others for the one selected, and what
// drives them high.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowTestColumnDialog(bool bNew)
{
	SCircuitTestColumn*	psColumn;
	CChars				szVolts;
	CChars				szReason;

	psColumn = bNew ? NULL : mpTestPane->GetSelectedColumn();
	if (!bNew && (psColumn == NULL))
	{
		return;
	}
	szVolts.Init();
	AppendVoltage(&szVolts, (psColumn != NULL) ? psColumn->fVolts : CIRCUIT_TEST_VOLTS, false);
	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, bNew ? LOGICIM_ADD_COLUMN_TITLE : LOGICIM_CHANGE_COLUMN_TITLE);
	mpTestName = mpDialog->AddTextField("Pin, or bus as A0..A15", (psColumn != NULL) ? psColumn->szPins.Text() : "");
	mpTestVolts = mpDialog->AddTextField("Driven high at (V)", szVolts.Text());
	szVolts.Kill();
	AddTestReason();
	mpDialog->SetApprover(this, &CLogicimWindowContent::ApproveTest);
	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szReason.Init();
		mpTestPane->SetColumn(bNew, mpTestName->GetText(), mpTestVolts->GetText(), &szReason);
		szReason.Kill();
	}
	mpTestReason = NULL;
	mpTestVolts = NULL;
	mpTestName = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for the file the part selected holds in the test, from the one it does
// or the test's folder.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowBrowseTestPartDialog(void)
{
	SCircuitTestPart*	psPart;
	CChars				szStart;

	if (!mpTestPane->HasSelectedFilePart())
	{
		return;
	}
	psPart = mpTestPane->GetSelectedPart();
	szStart.Init();
	if (psPart != NULL)
	{
		szStart.Append(&psPart->szContents);
	}
	else
	{
		mpTestPane->AppendDirectory(&szStart);
		szStart.Append(_FS_);
	}
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, "Program File", false, szStart.Text(), gasTestPartTypes, sizeof(gasTestPartTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	szStart.Kill();
	if (mpFileChooser->Show())
	{
		mpTestPane->SetPart(mpTestPane->GetPartsTable()->GetSelectedRow(), mpFileChooser->GetChosen());
	}
	mpFileChooser = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for the folder of LogiCim files whose tests are run, and the text file
// to write how they went to.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowRunFolderTestsDialog(void)
{
	CChars	szFolder;
	CChars	szFilename;

	if (ChooseFolderAndReport(LOGICIM_RUN_FOLDER_TESTS_TITLE, "Save Test Report", _FS_ "Tests.txt", gasTestReportTypes, sizeof(gasTestReportTypes) / sizeof(SFileChooserType), &szFolder, &szFilename))
	{
		RunFolderTests(szFolder.Text(), szFilename.Text());
	}
	szFilename.Kill();
	szFolder.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the tests of each LogiCim file under the folder, with their progress
// in a dialog that can cancel them if the window is shown, and writes how each
// went to the text file.  How many passed is told, or printed with no window
// shown.  False if there were none, they were cancelled, or the file couldn't
// be written.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::RunFolderTests(const char* szFolder, const char* szFilename)
{
	CChars		szReport;
	CChars		szText;
	CTextFile	cFile;
	bool		bResult;

	OTMallocHeld<CCircuitTestFiles>(mpTestFiles, szFolder, mpLogicimCircuit->GetFamilies(), Ptr<CCircuitFonts>(mpLogicimCircuit->GetFonts()));
	bResult = mpTestFiles->NumFiles() > 0;
	szText.Init(bResult ? "" : "No LogiCim file under the folder has a test.");
	if (bResult && mpWindow->IsShown())
	{
		OTMallocHeld<CProgressDialog>(mpImportDialog, mpWindow, &msDialogLook, LOGICIM_RUN_FOLDER_TESTS_TITLE, "");
		mpImportDialog->SetTicker(this, &CLogicimWindowContent::FolderTestsTick);
		bResult = mpImportDialog->Show();
		mpImportDialog = NULL;
	}
	else if (bResult)
	{
		mpTestFiles->RunAll();
	}
	if (bResult)
	{
		szReport.Init();
		mpTestFiles->AppendReport(&szReport);
		cFile.Init(szReport.Text());
		bResult = cFile.Write(szFilename);
		cFile.Kill();
		szReport.Kill();
		szText.Append(bResult ? "" : "The file couldn't be written.  ");
		mpTestFiles->AppendCounts(&szText);
	}
	if (!szText.Empty())
	{
		TellResult(LOGICIM_RUN_FOLDER_TESTS_TITLE, szText.Text());
	}
	szText.Kill();
	mpTestFiles = NULL;
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The progress dialog's tick: the tests are run in it, some each time.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FolderTestsTick(void)
{
	CChars	szDoing;
	size	uiDone;
	bool	bMore;

	bMore = mpTestFiles->Step(LOGICIM_FOLDER_TEST_EVENTS);
	szDoing.Init();
	uiDone = mpTestFiles->GetDone(&szDoing);
	mpImportDialog->SetText(szDoing.Text());
	mpImportDialog->SetProgress((int64)uiDone, (int64)mpTestFiles->NumFiles());
	szDoing.Kill();
	if (!bMore)
	{
		mpImportDialog->Finish();
	}
}
