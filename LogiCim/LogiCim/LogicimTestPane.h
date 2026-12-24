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
#ifndef __LOGICIM_TEST_PANE_H__
#define __LOGICIM_TEST_PANE_H__
#include "BaseLib/ArrayChars.h"
#include "BaseLib/Chars.h"
#include "LogicimLib/CircuitTest.h"
#include "SupportLib/FontColours.h"
#include "WindowLib/ComboBox.h"
#include "WindowLib/Command.h"
#include "WindowLib/GridContainer.h"
#include "WindowLib/Label.h"
#include "WindowLib/MenuContainer.h"
#include "WindowLib/SplitContainer.h"
#include "WindowLib/Table.h"
#include "WindowLib/Toolbar.h"
#include "WindowLib/Window.h"
#include "WindowLib/WindowTheme.h"


class CCircuitTestRun;
class CCircuitView;
class CLogicimCircuit;
struct SProjectFile;


//The Tests tool window: the tests of the circuit that's simulated, one of them shown as a table that is edited and run
//(see SCircuitTest).  Its columns are the row's number, each of the test's, the row's time and its note.
//
//A test runs on a simulation made for it (CCircuitEditor::StartTest), some of it each tick (Tick), all of it or a row
//at a time, and stops with the circuit as the last row left it.  Then a row's number is green or red, and a cell that
//is wrong is red and says what it was and what it should be.  The line under the table says how the test went, or what
//is wrong with the row selected or with what was typed.  Changing the test, or the circuit, takes all this away.
//
//Beside the table are the circuit's parts that a test can say are otherwise than they're drawn (SCircuitTestPart), if it
//has any: the file each memory is to hold and the time each reset is to last.  An empty one is as it's drawn.
//
//Its commands are in the window's command set (AddCommands); the ones that ask for something first are the content's.
class CLogicimTestPane : public CObject
{
CONSTRUCTABLE(CLogicimTestPane);
DESTRUCTABLE(CLogicimTestPane);
protected:
	Ptr<CWindow>			mpWindow;
	Ptr<CWindowTheme>		mpTheme;
	Ptr<CFontColours>		mpFontColours;
	CLogicimCircuit*		mpcLogicimCircuit;  //Not held: the content holds both.
	Ptr<CGridContainer>		mpContent;
	Ptr<CComboBox>			mpTests;
	Ptr<CToolbar>			mpToolbar;
	Ptr<CSplitContainer>	mpSplit;  //The table, and the parts to its right while there are any.
	Ptr<CGridContainer>		mpTableArea;
	Ptr<CTable>				mpParts;
	Ptr<CTable>				mpTable;  //Made again for other columns, NULL while there's no test.
	Ptr<CMenuContainer>		mpMenu;  //The table's.
	Ptr<CMenuContainer>		mpPartsMenu;
	Ptr<CLabel>				mpMessage;
	CChars					mszTest;  //The one shown, empty for none.
	CChars					mszShown;  //The circuit, its tests' names and the test shown, to tell when they change.
	CArrayChars				maszColumns;  //The table's captions.
	CArrayChars				maszParts;  //The paths of the parts in their table, the circuit's and then those it no longer has.
	CArrayInt				maiChanges;  //What of each is otherwise (ECircuitTestChange).
	size					muiRowsShown;  //How many of the run's results are in the table.
	bool					mbChanging;  //The table's own change is being made, which it shows already.
	bool					mbListing;  //The combo box is being filled.

public:
	void					Init(Ptr<CWindow> pWindow, Ptr<CWindowTheme> pTheme, Ptr<CFontColours> pFontColours, CLogicimCircuit* pcLogicimCircuit);
	void					Class(void) override;
	void					Free(void) override;

	void					AddCommands(CCommandSet* pcCommands);
	Ptr<CComponent>			Create(CCommandSet* pcCommands);
	void					AddMenuItems(Ptr<CMenuContainer> pMenu, CCommandSet* pcCommands);

	void					Follow(void);
	bool					Tick(int64 iMilliseconds);
	bool					IsRunning(void);

	SCircuitTest*			GetTest(void);
	bool					SelectTest(const char* szName);
	bool					CheckNewName(const char* szName, CChars* pszReason);
	bool					NewTest(const char* szName, CChars* pszReason);
	bool					RenameTest(const char* szName, CChars* pszReason);
	bool					CheckColumn(const char* szPins, const char* szVolts, CChars* pszReason);
	bool					SetColumn(bool bNew, const char* szPins, const char* szVolts, CChars* pszReason);
	SCircuitTestColumn*		GetSelectedColumn(void);
	bool					SetCell(int32 iRow, int32 iColumn, const char* szText);
	void					ClearSelectedCell(void);
	bool					SetPart(int32 iRow, const char* szText);
	SCircuitTestPart*		GetSelectedPart(void);
	bool					HasSelectedFilePart(void);
	void					AppendDirectory(CChars* pszDest);

	void					RemoveTest(void);
	void					RemoveColumn(void);
	void					AddRow(void);
	void					RemoveRow(void);
	void					RunTest(void);
	void					RunNextRow(void);
	void					RunToRow(void);
	void					StopTest(void);
	bool					CanHaveTest(void);
	bool					HasTest(void);
	bool					HasSelectedColumn(void);
	bool					HasSelectedRow(void);
	bool					HasRows(void);
	bool					HasRun(void);

	Ptr<CTable>				GetTable(void) const;
	Ptr<CTable>				GetPartsTable(void) const;
	const char*				GetMessage(void);
	bool					IsTableFocussed(void);

protected:
	CCircuitView*			GetCircuit(void);
	SProjectFile*			GetFile(void);
	CCircuitTestRun*		GetRun(void);
	void					AppendShown(CChars* pszDest);
	void					ListTests(void);
	void					ShowTest(void);
	void					CreateTable(CArrayChars* paszColumns);
	void					FillTable(SCircuitTest* psTest);
	void					ListParts(void);
	void					AppendPart(size uiPart, CChars* pszDest);
	void					ShowParts(void);
	void					CreatePartsTable(void);
	void					ShowTime(int32 iRow, SCircuitTest* psTest);
	void					ShowResults(void);
	void					ShowRowResult(size uiRow);
	void					ShowRowMessage(int32 iRow);
	void					AppendRunMessage(CChars* pszDest);
	void					TestSelected(void);
	void					CellSelected(void);
	void					CellChanged(void);
	void					PartSelected(void);
	void					PartChanged(void);
	void					PartDeletePressed(void);
	void					DeletePressed(void);
	void					ChangeTest(SCircuitTest* psTest);
	void					RunRows(size uiRows, bool bAgain);
	int32					GetSelectedTestColumn(void);
	bool					IsFocussed(Ptr<CTable> pTable);
};


#endif // __LOGICIM_TEST_PANE_H__
