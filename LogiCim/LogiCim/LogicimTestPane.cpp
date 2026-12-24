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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/Timer.h"
#include "BaseLib/XMLWriter.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/Voltage.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitTestRun.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimCircuit.h"
#include "LogicimTestPane.h"


//The table's first column, the rows' numbers, is before the test's.
#define TEST_PANE_ROW_COLUMN	0
#define TEST_PANE_FIRST_COLUMN	1

#define TEST_PANE_COMBO_WIDTH	200
#define TEST_PANE_PADDING		4

#define TEST_PANE_PART_COLUMN	0
#define TEST_PANE_WHAT_COLUMN	1
#define TEST_PANE_PART_TEXT_COLUMN	2

//How many of the simulation's times are run between looks at the clock.
#define TEST_PANE_EVENTS		200


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::Init(Ptr<CWindow> pWindow, Ptr<CWindowTheme> pTheme, Ptr<CFontColours> pFontColours, CLogicimCircuit* pcLogicimCircuit)
{
	PreInit();

	mpWindow = pWindow;
	mpTheme = pTheme;
	mpFontColours = pFontColours;
	mpcLogicimCircuit = pcLogicimCircuit;
	mszTest.Init();
	mszShown.Init();
	maszColumns.Init();
	maszParts.Init();
	maiChanges.Init();
	muiRowsShown = 0;
	mbChanging = false;
	mbListing = false;

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::Class(void)
{
	Transient();  //The UI is built by code: never saved.
	M_Pointer(mpWindow);
	M_Pointer(mpTheme);
	M_Pointer(mpFontColours);
	U_Pointer(mpcLogicimCircuit);
	M_Pointer(mpContent);
	M_Pointer(mpTests);
	M_Pointer(mpToolbar);
	M_Pointer(mpSplit);
	M_Pointer(mpTableArea);
	M_Pointer(mpParts);
	M_Pointer(mpTable);
	M_Pointer(mpMenu);
	M_Pointer(mpPartsMenu);
	M_Pointer(mpMessage);
	U_String(mszTest);
	U_String(mszShown);
	U_Unknown(CArrayChars, maszColumns);
	U_Unknown(CArrayChars, maszParts);
	U_Unknown(CArrayInt, maiChanges);
	U_Size(muiRowsShown);
	U_Bool(mbChanging);
	U_Bool(mbListing);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::Free(void)
{
	if (mpTests.IsNotNull())
	{
		mpTests->GetSelectionEvent()->Remove(this);
	}
	if (mpTable.IsNotNull())
	{
		mpTable->GetChangeEvent()->Remove(this);
		mpTable->GetSelectionEvent()->Remove(this);
	}
	if (mpParts.IsNotNull())
	{
		mpParts->GetChangeEvent()->Remove(this);
		mpParts->GetSelectionEvent()->Remove(this);
	}
	maiChanges.Kill();
	maszParts.Kill();
	maszColumns.Kill();
	mszShown.Kill();
	mszTest.Kill();
	mpcLogicimCircuit = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AddCommands(CCommandSet* pcCommands)
{
	pcCommands->Add("Test.Remove", "Remove Test", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RemoveTest)->SetEnabledCheck(this, &CLogicimTestPane::HasTest);
	pcCommands->Add("Test.RemoveColumn", "Remove Column", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RemoveColumn)->SetEnabledCheck(this, &CLogicimTestPane::HasSelectedColumn);
	pcCommands->Add("Test.AddRow", "Add Row", "", Ptr<CImageCel>(), this, &CLogicimTestPane::AddRow)->SetEnabledCheck(this, &CLogicimTestPane::HasTest);
	pcCommands->Add("Test.RemoveRow", "Remove Row", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RemoveRow)->SetEnabledCheck(this, &CLogicimTestPane::HasSelectedRow);
	pcCommands->Add("Test.Run", "Run Test", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RunTest)->SetEnabledCheck(this, &CLogicimTestPane::HasRows);
	pcCommands->Add("Test.RunRow", "Run Next Row", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RunNextRow)->SetEnabledCheck(this, &CLogicimTestPane::HasRows);
	pcCommands->Add("Test.RunToRow", "Run to Row", "", Ptr<CImageCel>(), this, &CLogicimTestPane::RunToRow)->SetEnabledCheck(this, &CLogicimTestPane::HasSelectedRow);
	pcCommands->Add("Test.Stop", "Stop Test", "", Ptr<CImageCel>(), this, &CLogicimTestPane::StopTest)->SetEnabledCheck(this, &CLogicimTestPane::HasRun);
}


//////////////////////////////////////////////////////////////////////////
//
// The commands of a test, for the Test menu and the table's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AddMenuItems(Ptr<CMenuContainer> pMenu, CCommandSet* pcCommands)
{
	pMenu->AddItem(pcCommands->Find("Test.Run"));
	pMenu->AddItem(pcCommands->Find("Test.RunRow"));
	pMenu->AddItem(pcCommands->Find("Test.RunToRow"));
	pMenu->AddItem(pcCommands->Find("Test.Stop"));
	pMenu->AddSeparator();
	pMenu->AddItem(pcCommands->Find("Test.AddRow"));
	pMenu->AddItem(pcCommands->Find("Test.RemoveRow"));
	pMenu->AddSeparator();
	pMenu->AddItem(pcCommands->Find("Test.AddColumn"));
	pMenu->AddItem(pcCommands->Find("Test.ChangeColumn"));
	pMenu->AddItem(pcCommands->Find("Test.RemoveColumn"));
	pMenu->AddSeparator();
	pMenu->AddItem(pcCommands->Find("Test.BrowsePart"));
}


//////////////////////////////////////////////////////////////////////////
//
// The tool window's content: the tests and their buttons over the table, and
// the message under it.
//
//////////////////////////////////////////////////////////////////////////
Ptr<CComponent> CLogicimTestPane::Create(CCommandSet* pcCommands)
{
	Ptr<CGridContainer>	pBar;
	Ptr<CFillContainer>	pMessage;

	OTMallocHeld<CMenuContainer>(mpMenu, mpWindow, mpTheme);
	AddMenuItems(mpMenu, pcCommands);
	OTMallocHeld<CMenuContainer>(mpPartsMenu, mpWindow, mpTheme);
	mpPartsMenu->AddItem(pcCommands->Find("Test.BrowsePart"));

	OTMallocHeld<CComboBox>(mpTests, mpWindow, mpTheme);
	mpTests->SetDesiredSize(TEST_PANE_COMBO_WIDTH, -1);
	mpTests->SetAlignment(CSH_Left, CSV_Center);
	mpTests->GetSelectionEvent()->Add(this, &CLogicimTestPane::TestSelected);
	OTMallocHeld<CToolbar>(mpToolbar, mpWindow, mpTheme, false);
	mpToolbar->AddCommand(pcCommands->Find("Test.New"));
	mpToolbar->AddSeparator();
	mpToolbar->AddCommand(pcCommands->Find("Test.Run"));
	mpToolbar->AddCommand(pcCommands->Find("Test.RunRow"));
	mpToolbar->AddCommand(pcCommands->Find("Test.RunToRow"));
	mpToolbar->AddCommand(pcCommands->Find("Test.Stop"));
	mpToolbar->AddSeparator();
	mpToolbar->AddCommand(pcCommands->Find("Test.AddRow"));
	mpToolbar->AddSeparator();
	mpToolbar->AddCommand(pcCommands->Find("Test.BrowsePart"));
	mpToolbar->SetAlignment(CSH_Stretch, CSV_Center);
	pBar = OTMalloc<CGridContainer>(mpWindow);
	pBar->SetAlignment(CSH_Stretch, CSV_Stretch);
	pBar->AddComponent(mpTests, 0, 0, 1, 1, 0, 1);
	pBar->AddComponent(mpToolbar, 1, 0, 1, 1, 1, 1);

	OTMallocHeld<CLabel>(mpMessage, mpWindow, mpTheme->GetFont(), "");
	mpMessage->SetShortens(true);
	mpMessage->SetAlignment(CSH_Stretch, CSV_Center);
	pMessage = OTMalloc<CFillContainer>(mpWindow);
	pMessage->SetInsets(TEST_PANE_PADDING, TEST_PANE_PADDING, TEST_PANE_PADDING, TEST_PANE_PADDING);
	pMessage->SetAlignment(CSH_Stretch, CSV_Stretch);
	pMessage->AddComponent(mpMessage);

	CreatePartsTable();
	OTMallocHeld<CGridContainer>(mpTableArea, mpWindow);
	mpTableArea->SetAlignment(CSH_Stretch, CSV_Stretch);
	OTMallocHeld<CSplitContainer>(mpSplit, mpWindow, mpTheme, true);
	mpSplit->SetAlignment(CSH_Stretch, CSV_Stretch);
	mpSplit->SetComponents(mpTableArea, mpParts);
	mpSplit->SetSecondShown(false);

	OTMallocHeld<CGridContainer>(mpContent, mpWindow);
	mpContent->SetAlignment(CSH_Stretch, CSV_Stretch);
	mpContent->AddComponent(pBar, 0, 0, 1, 1, 1, 0);
	mpContent->AddComponent(mpSplit, 0, 1, 1, 1, 1, 1);
	mpContent->AddComponent(pMessage, 0, 2, 1, 1, 1, 0);
	return mpContent;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit that's simulated, whose tests they are.  An instance in it
// that's entered is looked into, as while its test is run.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CLogicimTestPane::GetCircuit(void) { return mpcLogicimCircuit->GetEditor()->GetTopCircuit(); }
SProjectFile* CLogicimTestPane::GetFile(void) { return GetCircuit()->GetFile(); }
CCircuitTestRun* CLogicimTestPane::GetRun(void) { return mpcLogicimCircuit->GetEditor()->GetTestRun(); }
Ptr<CTable> CLogicimTestPane::GetTable(void) const { return mpTable; }
Ptr<CTable> CLogicimTestPane::GetPartsTable(void) const { return mpParts; }
const char* CLogicimTestPane::GetMessage(void) { return mpMessage->GetText(); }
bool CLogicimTestPane::IsRunning(void) { return HasRun() && GetRun()->IsRunning(); }
bool CLogicimTestPane::CanHaveTest(void) { return GetCircuit() != NULL; }
bool CLogicimTestPane::HasTest(void) { return GetTest() != NULL; }
bool CLogicimTestPane::HasRows(void) { return HasTest() && (GetTest()->asRows.NumElements() > 0); }
bool CLogicimTestPane::HasRun(void) { return GetRun() != NULL; }
bool CLogicimTestPane::HasSelectedColumn(void) { return GetSelectedTestColumn() >= 0; }
bool CLogicimTestPane::HasSelectedRow(void) { return HasTest() && mpTable.IsNotNull() && (mpTable->GetSelectedRow() >= 0); }


//////////////////////////////////////////////////////////////////////////
//
// The test shown, NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTest* CLogicimTestPane::GetTest(void)
{
	SCircuitTest*	psTest;

	if ((GetCircuit() == NULL) || mszTest.Empty())
	{
		return NULL;
	}
	psTest = GetFile()->cTests.FindTest(mszTest.Text());
	return ((psTest != NULL) && psTest->szCircuit.Equals(GetCircuit()->GetTypeName())) ? psTest : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The test's column that the selected cell is in, -1 if it's in none.
//
//////////////////////////////////////////////////////////////////////////
int32 CLogicimTestPane::GetSelectedTestColumn(void)
{
	int32	iColumn;

	if (!HasTest() || mpTable.IsNull())
	{
		return -1;
	}
	iColumn = mpTable->GetSelectedColumn() - TEST_PANE_FIRST_COLUMN;
	return (iColumn < (int32)GetTest()->asColumns.NumElements()) ? iColumn : -1;
}


//////////////////////////////////////////////////////////////////////////
//
// NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestColumn* CLogicimTestPane::GetSelectedColumn(void)
{
	return HasSelectedColumn() ? GetTest()->asColumns.Get((size)GetSelectedTestColumn()) : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// What the pane shows, as text: another text is something else to show.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AppendShown(CChars* pszDest)
{
	CXMLWriter	cWriter;
	size		i;

	ListParts();
	if (GetCircuit() == NULL)
	{
		return;
	}
	AppendDirectory(pszDest);  //The files' paths are from it.
	for (i = 0; i < maszParts.NumElements(); i++)
	{
		pszDest->AppendList(maszParts.GetText(i), "\n", NULL);
	}
	pszDest->AppendList(GetCircuit()->GetKey(), "\n", NULL);
	for (i = 0; i < GetFile()->cTests.NumTests(); i++)
	{
		pszDest->AppendList(GetFile()->cTests.GetTest(i)->szName.Text(), "\n", NULL);
	}
	if (HasTest())
	{
		cWriter.Init();
		GetTest()->SaveXML(&cWriter);
		pszDest->Append(cWriter.GetText());
		cWriter.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pane made to show the simulated circuit's tests as they are now.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::Follow(void)
{
	CChars	szShown;

	if (mpContent.IsNull())
	{
		return;
	}
	if (!HasTest())
	{
		mszTest.Clear();
	}
	szShown.Init();
	AppendShown(&szShown);
	if (!szShown.Equals(&mszShown) || (HasTest() == mpTable.IsNull()))
	{
		mszShown.Set(szShown.Text());
		ListTests();
		if (!mbChanging)
		{
			ShowTest();
		}
	}
	szShown.Kill();
	ShowResults();
	mpToolbar->Refresh();
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's tests in the combo box, with the one shown selected: the
// first if it isn't one of them.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ListTests(void)
{
	CCircuitTests*	pcTests;
	size			i;

	mbListing = true;
	mpTests->RemoveAllItems();
	for (i = 0; CanHaveTest() && (i < GetFile()->cTests.NumTests()); i++)
	{
		pcTests = &GetFile()->cTests;
		if (pcTests->GetTest(i)->szCircuit.Equals(GetCircuit()->GetTypeName()))
		{
			mpTests->AddItem(pcTests->GetTest(i)->szName.Text());
			if (mszTest.Empty())
			{
				mszTest.Set(pcTests->GetTest(i)->szName.Text());
			}
		}
	}
	mpTests->SelectText(mszTest.Text());
	mbListing = false;

	//The first was chosen: what's shown is of it.
	mszShown.Clear();
	AppendShown(&mszShown);
}


//////////////////////////////////////////////////////////////////////////
//
// The table of the test shown, with the cell that was selected still so if
// there is one there.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowTest(void)
{
	SCircuitTest*	psTest;
	CArrayChars		aszColumns;
	CChars*			pszColumn;
	int32			iRow;
	int32			iColumn;
	size			i;

	psTest = GetTest();
	iRow = mpTable.IsNotNull() ? mpTable->GetSelectedRow() : -1;
	iColumn = mpTable.IsNotNull() ? mpTable->GetSelectedColumn() : -1;
	aszColumns.Init();
	if (psTest != NULL)
	{
		aszColumns.Add("Row");
		for (i = 0; i < psTest->asColumns.NumElements(); i++)
		{
			pszColumn = aszColumns.Add(psTest->asColumns.Get(i)->szPins.Text());
			if (psTest->asColumns.Get(i)->fVolts != CIRCUIT_TEST_VOLTS)
			{
				pszColumn->Append(" ");
				AppendVoltage(pszColumn, psTest->asColumns.Get(i)->fVolts);
			}
		}
		aszColumns.Add("Time (ns)");
		aszColumns.Add("Note");
	}
	if (!aszColumns.Equals(&maszColumns))
	{
		CreateTable(&aszColumns);
	}
	aszColumns.Kill();
	ShowParts();
	mpMessage->SetText("");
	if (psTest == NULL)
	{
		return;
	}

	FillTable(psTest);
	if (iRow >= 0)
	{
		iRow = (iRow < mpTable->NumRows()) ? iRow : mpTable->NumRows() - 1;
		mpTable->SelectCell(iRow, (iColumn < mpTable->NumColumns()) ? iColumn : mpTable->NumColumns() - 1);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The parts the test shown can have otherwise, and any it has that its
// circuit hasn't.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ListParts(void)
{
	SCircuitTest*	psTest;
	size			i;

	maszParts.ReInit();
	maiChanges.ReInit();
	psTest = GetTest();
	if (psTest == NULL)
	{
		return;
	}
	GetCircuitTestParts(GetCircuit(), &maszParts, &maiChanges);
	for (i = 0; i < psTest->asParts.NumElements(); i++)
	{
		if (!maszParts.Contains(psTest->asParts.Get(i)->szPath.Text()))
		{
			maszParts.Add(psTest->asParts.Get(i)->szPath.Text());
			maiChanges.Add(CTC_None);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The folder the test's file is in, empty for a project that has no file yet.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AppendDirectory(CChars* pszDest)
{
	const char*	szFilename;

	szFilename = GetFile()->IsOwn() ? mpcLogicimCircuit->GetFilename() : GetFile()->szPath.Text();
	if (!StrEmpty(szFilename))
	{
		GetFileDirectory(pszDest, szFilename);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What the test has the part be, a file by its path from the test's folder.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AppendPart(size uiPart, CChars* pszDest)
{
	SCircuitTestPart*	psPart;
	CChars				szDirectory;

	psPart = GetTest()->FindPart(maszParts.GetText(uiPart));
	if (psPart == NULL)
	{
		return;
	}
	psPart->AppendText(pszDest);
	szDirectory.Init();
	AppendDirectory(&szDirectory);
	if ((psPart->GetChange() == CTC_Contents) && !szDirectory.Empty())
	{
		ChangeFilePath(pszDest, szDirectory.Text(), true);
	}
	szDirectory.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The parts' rows; their table is hidden if there are none.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowParts(void)
{
	static const char*	aszWhats[] = { "Not in the circuit", "Program file", "Reset time (ns)", "Debounce time (ns)" };
	CChars				sz;
	int32				iRow;
	int32				iSelected;

	iSelected = mpParts->GetSelectedRow();
	mpSplit->SetSecondShown(maszParts.NumElements() > 0);
	mpParts->RemoveAllRows();
	mpParts->AddRows((int32)maszParts.NumElements());
	for (iRow = 0; iRow < mpParts->NumRows(); iRow++)
	{
		sz.Init();
		AppendPart((size)iRow, &sz);
		mpParts->SetCellText(iRow, TEST_PANE_PART_COLUMN, maszParts.GetText((size)iRow));
		mpParts->SetCellText(iRow, TEST_PANE_WHAT_COLUMN, aszWhats[maiChanges.GetValue((size)iRow)]);
		mpParts->SetCellText(iRow, TEST_PANE_PART_TEXT_COLUMN, sz.Text());
		mpParts->SetCellEditable(iRow, TEST_PANE_PART_TEXT_COLUMN, maiChanges.GetValue((size)iRow) != CTC_None);
		sz.Kill();
	}
	if ((iSelected >= 0) && (mpParts->NumRows() > 0))
	{
		mpParts->SelectCell((iSelected < mpParts->NumRows()) ? iSelected : mpParts->NumRows() - 1, TEST_PANE_PART_TEXT_COLUMN);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::CreatePartsTable(void)
{
	OTMallocHeld<CTable>(mpParts, mpWindow, mpTheme);
	mpParts->SetScrollsSideways(true);
	mpParts->SetAlignment(CSH_Stretch, CSV_Stretch);
	mpParts->AddColumn("Part", TCK_Text, 0);
	mpParts->AddColumn("", TCK_Text, 0);
	mpParts->AddColumn("In this Test", TCK_Text, 1);
	mpParts->SetColumnEditable(TEST_PANE_PART_COLUMN, false);
	mpParts->SetColumnEditable(TEST_PANE_WHAT_COLUMN, false);
	mpParts->GetChangeEvent()->Add(this, &CLogicimTestPane::PartChanged);
	mpParts->GetSelectionEvent()->Add(this, &CLogicimTestPane::PartSelected);
	mpParts->GetList()->SetContextMenu(mpPartsMenu);
	mpParts->GetList()->AddInputAction(CIC_Delete, this, &CLogicimTestPane::PartDeletePressed);
}


//////////////////////////////////////////////////////////////////////////
//
// A table of the columns in place of the last one, or none for none.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::CreateTable(CArrayChars* paszColumns)
{
	bool	bFocussed;
	size	i;

	bFocussed = mpTable.IsNotNull() && IsFocussed(mpTable);
	if (mpTable.IsNotNull())
	{
		mpTable->GetChangeEvent()->Remove(this);
		mpTable->GetSelectionEvent()->Remove(this);
		mpTableArea->RemoveComponent(mpTable);
		mpTable = NULL;
	}
	maszColumns.Kill();
	maszColumns.Init(paszColumns);
	if (paszColumns->NumElements() == 0)
	{
		return;
	}
	OTMallocHeld<CTable>(mpTable, mpWindow, mpTheme);
	mpTable->SetAlignment(CSH_Stretch, CSV_Stretch);
	mpTable->SetScrollsSideways(true);
	for (i = 0; i < paszColumns->NumElements(); i++)
	{
		mpTable->AddColumn(paszColumns->GetText(i), TCK_Text, (i + 1 == paszColumns->NumElements()) ? 1 : 0);
	}
	mpTable->SetColumnEditable(TEST_PANE_ROW_COLUMN, false);
	mpTable->GetChangeEvent()->Add(this, &CLogicimTestPane::CellChanged);
	mpTable->GetSelectionEvent()->Add(this, &CLogicimTestPane::CellSelected);
	mpTable->GetList()->SetContextMenu(mpMenu);
	mpTable->GetList()->AddInputAction(CIC_Delete, this, &CLogicimTestPane::DeletePressed);
	mpTableArea->AddComponent(mpTable, 0, 0, 1, 1, 1, 1);
	if (bFocussed)
	{
		mpWindow->GetFocus()->SetFocus(mpTable->GetList());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::FillTable(SCircuitTest* psTest)
{
	SCircuitTestRow*	psRow;
	CChars				sz;
	int32				iRow;
	size				i;

	mpTable->RemoveAllRows();
	mpTable->AddRows((int32)psTest->asRows.NumElements());
	for (iRow = 0; iRow < mpTable->NumRows(); iRow++)
	{
		psRow = psTest->asRows.Get((size)iRow);
		sz.Init();
		sz.Append(iRow + 1);
		mpTable->SetCellText(iRow, TEST_PANE_ROW_COLUMN, sz.Text());
		sz.Kill();
		for (i = 0; i < psRow->aszCells.NumElements(); i++)
		{
			mpTable->SetCellText(iRow, TEST_PANE_FIRST_COLUMN + (int32)i, psRow->aszCells.GetText(i));
		}
		ShowTime(iRow, psTest);
		mpTable->SetCellText(iRow, mpTable->NumColumns() - 1, psRow->szNote.Text());
	}
	muiRowsShown = 0;
}


//////////////////////////////////////////////////////////////////////////
//
// The row's time in nanoseconds, empty if it has none.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowTime(int32 iRow, SCircuitTest* psTest)
{
	CChars	sz;
	int64	iTime;

	sz.Init();
	iTime = psTest->asRows.Get((size)iRow)->iTime;
	if (iTime > 0)
	{
		sz.Append(TimeToNanoseconds(iTime));
	}
	mpTable->SetCellText(iRow, TEST_PANE_FIRST_COLUMN + (int32)psTest->asColumns.NumElements(), sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The rows that have run since last shown, and how the test is going.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowResults(void)
{
	CCircuitTestRun*	pcRun;
	CChars				sz;
	bool				bShown;

	if (mpTable.IsNull())
	{
		return;
	}
	pcRun = GetRun();
	if ((pcRun == NULL) || !pcRun->GetTest()->szName.Equals(&mszTest))
	{
		if (muiRowsShown > 0)
		{
			mpTable->ClearMarks();
			mpMessage->SetText("");
			muiRowsShown = 0;
		}
		return;
	}
	bShown = false;
	for (; muiRowsShown < pcRun->NumRowsRun(); muiRowsShown++)
	{
		ShowRowResult(muiRowsShown);
		bShown = true;
	}
	sz.Init();
	AppendRunMessage(&sz);
	if (!sz.Empty() && (bShown || IsRunning() || !pcRun->CanRun()))
	{
		mpMessage->SetText(sz.Text());
	}
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The row's number green if it passed, else red, with each cell that was
// wrong: "5B, not 5A".
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowRowResult(size uiRow)
{
	SCircuitTestRowResult*	psResult;
	const char*				szCell;
	Ptr<CFont>				pFailed;
	CChars					sz;
	bool					bPassed;
	size					i;

	psResult = GetRun()->GetResult(uiRow);
	pFailed = mpFontColours->GetFont(mpTheme->GetColour(TC_Failure));
	bPassed = psResult->eResult == CTRS_Passed;
	mpTable->MarkCell((int32)uiRow, TEST_PANE_ROW_COLUMN, mpTable->GetCellText((int32)uiRow, TEST_PANE_ROW_COLUMN), bPassed ? mpFontColours->GetFont(mpTheme->GetColour(TC_Success)) : pFailed);
	for (i = 0; i < psResult->asReads.NumElements(); i++)
	{
		if (psResult->asReads.Get(i)->bWrong)
		{
			szCell = GetRun()->GetTest()->asRows.Get(uiRow)->aszCells.GetText(i);
			sz.Init(psResult->asReads.Get(i)->szRead.Text());
			sz.AppendList(", not ", (szCell[0] == '=') ? &szCell[1] : szCell, NULL);
			mpTable->MarkCell((int32)uiRow, TEST_PANE_FIRST_COLUMN + (int32)i, sz.Text(), pFailed);
			sz.Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Why the test can't run, what it is doing, or how it went.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AppendRunMessage(CChars* pszDest)
{
	CCircuitTestRun*	pcRun;
	CChars				szError;
	size				uiRows;
	size				uiFailed;
	size				i;

	pcRun = GetRun();
	uiRows = pcRun->GetTest()->asRows.NumElements();
	if (!pcRun->CanRun())
	{
		szError.Init(pcRun->GetError());
		szError.Replace('\n', ' ');
		pszDest->AppendList("It can't be run: ", szError.Text(), NULL);
		szError.Kill();
		return;
	}
	if (pcRun->IsRunning())
	{
		pszDest->Append((pcRun->NumRowsRun() == 0) ? "Powering up, then row " : "Running row ");
		pszDest->Append(pcRun->NumRowsRun() + 1);
		pszDest->Append(" of ");
		pszDest->Append(uiRows);
		return;
	}
	uiFailed = 0;
	for (i = 0; i < pcRun->NumRowsRun(); i++)
	{
		uiFailed += (pcRun->GetResult(i)->eResult == CTRS_Failed) ? 1 : 0;
	}
	if (uiFailed > 0)
	{
		pszDest->Append("Failed: ");
		pszDest->Append(uiFailed);
		pszDest->Append(" of the ");
		pszDest->Append(pcRun->NumRowsRun());
		pszDest->Append(" rows run");
	}
	else if (pcRun->NumRowsRun() == uiRows)
	{
		pszDest->Append("Passed");
	}
	else
	{
		pszDest->Append("Passed so far: ");
		pszDest->Append(pcRun->NumRowsRun());
		pszDest->Append(" of ");
		pszDest->Append(uiRows);
		pszDest->Append(" rows");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What was wrong with the row, if it has run and failed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ShowRowMessage(int32 iRow)
{
	CCircuitTestRun*	pcRun;
	CChars				sz;

	pcRun = GetRun();
	if ((pcRun == NULL) || (iRow < 0) || ((size)iRow >= pcRun->NumRowsRun()) || (pcRun->GetResult((size)iRow)->eResult != CTRS_Failed))
	{
		return;
	}
	sz.Init("Row ");
	sz.Append(iRow + 1);
	sz.Append(": ");
	pcRun->AppendWrong(&sz, (size)iRow);
	mpMessage->SetText(sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the test on for so long.  Once it has got to the row that was wanted
// that row is selected, or the first that failed if the whole table was run.
// True if there's more to run.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::Tick(int64 iMilliseconds)
{
	CCircuitTestRun*	pcRun;
	int64				iEnd;
	int32				iRow;
	size				i;

	pcRun = GetRun();
	if (!IsRunning())
	{
		return false;
	}
	iEnd = GetDebugTickCount() + iMilliseconds;
	while (pcRun->Step(TEST_PANE_EVENTS) && (GetDebugTickCount() < iEnd))
	{
	}
	ShowResults();
	if (pcRun->IsRunning())
	{
		return true;
	}

	iRow = (int32)pcRun->NumRowsRun() - 1;
	for (i = pcRun->NumRowsRun(); (i > 0) && (pcRun->GetResult() == CTRS_Failed) && (pcRun->NumRowsRun() == pcRun->GetTest()->asRows.NumElements()); i--)
	{
		iRow = (pcRun->GetResult(i - 1)->eResult == CTRS_Failed) ? (int32)i - 1 : iRow;
	}
	mpTable->SelectCell(iRow, (mpTable->GetSelectedColumn() >= 0) ? mpTable->GetSelectedColumn() : TEST_PANE_FIRST_COLUMN);
	mpToolbar->Refresh();
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// So many of the rows, on from those that have run or from the start again.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RunRows(size uiRows, bool bAgain)
{
	if (bAgain || (GetRun() == NULL) || !GetRun()->CanRun())
	{
		mpcLogicimCircuit->GetEditor()->EndTest();
		ShowResults();
		if (!mpcLogicimCircuit->GetEditor()->StartTest(GetFile(), mszTest.Text()))
		{
			return;
		}
	}
	GetRun()->RunTo(uiRows);
	ShowResults();
	mpToolbar->Refresh();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RunTest(void) { RunRows(MAX_SIZE, true); }


//////////////////////////////////////////////////////////////////////////
//
// From the first row again once they have all run.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RunNextRow(void)
{
	size	uiRun;

	uiRun = HasRun() ? GetRun()->NumRowsRun() : 0;
	if (uiRun == GetTest()->asRows.NumElements())
	{
		uiRun = 0;
	}
	RunRows(uiRun + 1, uiRun == 0);
}


//////////////////////////////////////////////////////////////////////////
//
// From the first row again if the selected one has run.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RunToRow(void)
{
	size	uiRow;

	uiRow = (size)mpTable->GetSelectedRow();
	RunRows(uiRow + 1, HasRun() && (GetRun()->NumRowsRun() > uiRow));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::StopTest(void)
{
	mpcLogicimCircuit->GetEditor()->EndTest();
	mpMessage->SetText("");
	ShowResults();
	mpToolbar->Refresh();
}


//////////////////////////////////////////////////////////////////////////
//
// The combo box's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::TestSelected(void)
{
	if (!mbListing)
	{
		SelectTest(mpTests->GetSelectedText());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The test shown from here on; one that is run is stopped.  False if the
// circuit has no such test.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::SelectTest(const char* szName)
{
	CChars	szWas;

	szWas.Init(&mszTest);
	mszTest.Set(szName);
	if (!HasTest())
	{
		mszTest.Set(szWas.Text());
		szWas.Kill();
		return false;
	}
	if (!szWas.Equals(szName))
	{
		mpcLogicimCircuit->GetEditor()->EndTest();
	}
	szWas.Kill();
	Follow();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::CellSelected(void)
{
	ShowRowMessage(mpTable->GetSelectedRow());
	mpToolbar->Refresh();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::CellChanged(void)
{
	SetCell(mpTable->GetChangedRow(), mpTable->GetChangedColumn(), mpTable->GetCellText(mpTable->GetChangedRow(), mpTable->GetChangedColumn()));
}


//////////////////////////////////////////////////////////////////////////
//
// The text of a cell of the table: one of the test's, or its row's time or
// note.  One that can't be read is kept, to be put right, and the message
// says why; but a time must be one.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::SetCell(int32 iRow, int32 iColumn, const char* szText)
{
	SCircuitTest		sTest;
	SCircuitTestCell	sCell;
	CChars				szError;
	float64				fTime;
	char*				szEnd;
	int32				iTime;

	if (!HasTest() || (iRow < 0) || (iRow >= mpTable->NumRows()) || (iColumn < TEST_PANE_FIRST_COLUMN) || (iColumn >= mpTable->NumColumns()))
	{
		return false;
	}
	szError.Init();
	sTest.Init(GetTest());
	iTime = TEST_PANE_FIRST_COLUMN + (int32)sTest.asColumns.NumElements();
	if (iColumn < iTime)
	{
		sCell.Parse(szText, GetCircuitTestWidth(GetCircuit(), sTest.asColumns.Get((size)(iColumn - TEST_PANE_FIRST_COLUMN))->szPins.Text()), &szError);
		sTest.SetCell((size)iRow, (size)(iColumn - TEST_PANE_FIRST_COLUMN), szText);
	}
	else if (iColumn == iTime)
	{
		fTime = strtod(szText, &szEnd);
		if ((*szEnd != '\0') || (fTime < 0))
		{
			szError.AppendList(szText, " isn't a time in nanoseconds", NULL);
			fTime = TimeToNanoseconds(sTest.asRows.Get((size)iRow)->iTime);
		}
		sTest.asRows.Get((size)iRow)->iTime = NanosecondsToTime(fTime);
	}
	else
	{
		sTest.asRows.Get((size)iRow)->szNote.Set(szText);
	}

	mpTable->ClearMarks();
	muiRowsShown = 0;
	mbChanging = true;
	ChangeTest(&sTest);
	mbChanging = false;
	mpTable->SetCellText(iRow, iColumn, (iColumn < iTime) ? sTest.asRows.Get((size)iRow)->aszCells.GetText((size)(iColumn - TEST_PANE_FIRST_COLUMN)) : szText);
	ShowTime(iRow, &sTest);
	mpMessage->SetText(szError.Text());
	szError.Kill();
	sTest.Kill();
	return true;
}


void CLogicimTestPane::DeletePressed(void) { ClearSelectedCell(); }


//////////////////////////////////////////////////////////////////////////
//
// The file or the time that the test has the part of a row of the parts be,
// empty for it as it's drawn.  A file's path can be from the test's folder.
// One that isn't there is kept, and the message says so; but a time must be
// one.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::SetPart(int32 iRow, const char* szText)
{
	SCircuitTest		sTest;
	ECircuitTestChange	eChange;
	CChars				szDirectory;
	CChars				szSet;
	CChars				szError;
	CFileUtil			cFileUtil;

	if (!HasTest() || (iRow < 0) || ((size)iRow >= maszParts.NumElements()))
	{
		return false;
	}
	eChange = (ECircuitTestChange)maiChanges.GetValue((size)iRow);
	szSet.Init(szText);
	szError.Init();
	szDirectory.Init();
	AppendDirectory(&szDirectory);
	if (eChange == CTC_Contents)
	{
		ChangeFilePath(&szSet, szDirectory.Text(), false);
		if (!szSet.Empty() && !cFileUtil.Exists(szSet.Text()))
		{
			szError.AppendList("There is no file ", szSet.Text(), NULL);
		}
	}
	szDirectory.Kill();

	sTest.Init(GetTest());
	if (sTest.SetPart(maszParts.GetText((size)iRow), eChange, szSet.Text(), &szError))
	{
		//The row's own change is shown already, but one of a part that has gone goes.
		mpTable->ClearMarks();
		muiRowsShown = 0;
		mbChanging = eChange != CTC_None;
		ChangeTest(&sTest);
		mbChanging = false;
	}
	sTest.Kill();
	if (eChange != CTC_None)
	{
		szSet.Clear();
		AppendPart((size)iRow, &szSet);
		mpParts->SetCellText(iRow, TEST_PANE_PART_TEXT_COLUMN, szSet.Text());
	}
	szSet.Kill();
	mpMessage->SetText(szError.Text());
	szError.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::PartChanged(void) { SetPart(mpParts->GetChangedRow(), mpParts->GetCellText(mpParts->GetChangedRow(), TEST_PANE_PART_TEXT_COLUMN)); }
void CLogicimTestPane::PartDeletePressed(void) { SetPart(mpParts->GetSelectedRow(), ""); }
void CLogicimTestPane::PartSelected(void) { mpToolbar->Refresh(); }


//////////////////////////////////////////////////////////////////////////
//
// Whether the row selected in the parts' table is one that holds a file.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::HasSelectedFilePart(void)
{
	return HasTest() && (mpParts->GetSelectedRow() >= 0) && (maiChanges.GetValue((size)mpParts->GetSelectedRow()) == CTC_Contents);
}


//////////////////////////////////////////////////////////////////////////
//
// What the test says of the selected part, NULL if nothing.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestPart* CLogicimTestPane::GetSelectedPart(void)
{
	return (HasTest() && (mpParts->GetSelectedRow() >= 0)) ? GetTest()->FindPart(maszParts.GetText((size)mpParts->GetSelectedRow())) : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The Delete key over the tables, and Edit's Delete while one has the focus.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ClearSelectedCell(void)
{
	if (IsFocussed(mpParts))
	{
		PartDeletePressed();
	}
	else if (HasSelectedRow())
	{
		SetCell(mpTable->GetSelectedRow(), mpTable->GetSelectedColumn(), "");
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::IsTableFocussed(void) { return (mpTable.IsNotNull() && IsFocussed(mpTable)) || IsFocussed(mpParts); }
bool CLogicimTestPane::IsFocussed(Ptr<CTable> pTable) { return mpWindow->GetFocus()->GetFocussedComponent() == &pTable->GetList(); }


//////////////////////////////////////////////////////////////////////////
//
// A change undo takes back; the pane follows it, as the project does.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::ChangeTest(SCircuitTest* psTest)
{
	mpcLogicimCircuit->GetEditor()->SetTest(GetFile(), psTest);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a test can be called that, with why not appended to pszReason.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::CheckNewName(const char* szName, CChars* pszReason)
{
	if (StrEmpty(szName))
	{
		pszReason->Append("It needs a name.");
		return false;
	}
	if (GetFile()->cTests.FindTest(szName) != NULL)
	{
		pszReason->Append("The file has a test of that name.");
		return false;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A test of the circuit, with a column for each of its pins or buses and an
// empty row.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::NewTest(const char* szName, CChars* pszReason)
{
	SCircuitTest	sTest;

	if (!CheckNewName(szName, pszReason))
	{
		return false;
	}
	sTest.Init(szName, GetCircuit()->GetTypeName());
	AddCircuitTestColumns(&sTest, GetCircuit());
	sTest.InsertRow(0);
	mszTest.Set(szName);
	ChangeTest(&sTest);
	sTest.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::RenameTest(const char* szName, CChars* pszReason)
{
	CChars	szWas;

	if (!HasTest() || !CheckNewName(szName, pszReason))
	{
		return false;
	}
	szWas.Init(&mszTest);
	mszTest.Set(szName);
	mpcLogicimCircuit->GetEditor()->RenameTest(GetFile(), szWas.Text(), szName);
	szWas.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RemoveTest(void)
{
	mpcLogicimCircuit->GetEditor()->RemoveTest(GetFile(), mszTest.Text());
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a column can be of the pins, driven to so many volts.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::CheckColumn(const char* szPins, const char* szVolts, CChars* pszReason)
{
	char*	szEnd;

	if (StrEmpty(szPins))
	{
		pszReason->Append("It needs a pin, or a bus as A0..A15.");
		return false;
	}
	if ((strtod(szVolts, &szEnd) <= 0) || (*szEnd != '\0'))
	{
		pszReason->AppendList(szVolts, " isn't a voltage.", NULL);
		return false;
	}
	return CheckCircuitTestPins(GetCircuit(), szPins, pszReason);
}


//////////////////////////////////////////////////////////////////////////
//
// The selected column's pins, or those of a new one after the others.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimTestPane::SetColumn(bool bNew, const char* szPins, const char* szVolts, CChars* pszReason)
{
	SCircuitTest		sTest;
	SCircuitTestColumn*	psColumn;

	if (!HasTest() || (!bNew && !HasSelectedColumn()) || !CheckColumn(szPins, szVolts, pszReason))
	{
		return false;
	}
	sTest.Init(GetTest());
	psColumn = bNew ? sTest.AddColumn(szPins) : sTest.asColumns.Get((size)GetSelectedTestColumn());
	psColumn->szPins.Set(szPins);
	psColumn->fVolts = (float32)strtod(szVolts, NULL);
	ChangeTest(&sTest);
	sTest.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RemoveColumn(void)
{
	SCircuitTest	sTest;

	sTest.Init(GetTest());
	sTest.RemoveColumn((size)GetSelectedTestColumn());
	ChangeTest(&sTest);
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An empty row after the selected one, or the last, which is selected then.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::AddRow(void)
{
	SCircuitTest	sTest;
	int32			iRow;
	int32			iColumn;

	sTest.Init(GetTest());
	iRow = HasSelectedRow() ? mpTable->GetSelectedRow() + 1 : (int32)sTest.asRows.NumElements();
	iColumn = HasSelectedRow() ? mpTable->GetSelectedColumn() : TEST_PANE_FIRST_COLUMN;
	sTest.InsertRow((size)iRow);
	ChangeTest(&sTest);
	sTest.Kill();
	mpTable->SelectCell(iRow, iColumn);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimTestPane::RemoveRow(void)
{
	SCircuitTest	sTest;

	sTest.Init(GetTest());
	sTest.RemoveRow((size)mpTable->GetSelectedRow());
	ChangeTest(&sTest);
	sTest.Kill();
}
