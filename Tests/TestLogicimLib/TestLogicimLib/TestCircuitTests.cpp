#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/LongTime.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitTest.h"
#include "LogicimLib/CircuitTestRun.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimLib/PullView.h"
#include "LogicimLib/ValueView.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertFile.h"
#include "TestEditor.h"


#define TESTED_FILE			"Output" _FS_ "Tested" _FS_ "Tested.xml"
#define TESTED_SAVED_FILE	"Output" _FS_ "Tested" _FS_ "Saved.xml"


//////////////////////////////////////////////////////////////////////////
//
// A pin on the port, as the circuit shows it.
//
//////////////////////////////////////////////////////////////////////////
static void AddTestedPin(CCircuitView* pcCircuit, CComponentView* pcPart, const char* szPort, const char* szName, int32 iBitWidth, CCircuitFonts* pcFonts)
{
	CPinView*	pcPin;
	SInt32Vec2	sPosition;

	AssertNotNull(pcPart->GetPortView(szPort));
	sPosition = pcPart->GetPortView(szPort)->GetGridPosition();
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(sPosition.x, sPosition.y, ROT_East, szName, "LVC", false, iBitWidth, RADIX_Hexadecimal, pcFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, 0, false, false);
	pcCircuit->Add(pcPin);
}


//////////////////////////////////////////////////////////////////////////
//
// A "Register": a 74LVC574 from bus D to bus Q with CLK and ~{OE}, and two
// buffers, of A0 and A1 with ~{E0} and ~{E1}, onto Y0 and Y1.  Y0 is pulled
// up.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* AddTestedCircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*			pcCircuit;
	CLogic74PackageView*	pcRegister;
	CLogic74PackageView*	pcBuffers;
	CPullView*				pcPull;
	SInt32Vec2				sPull;
	SInt32Vec2				sPosition;

	pcCircuit = pcEditor->AddCircuit("Register");
	pcRegister = NewMalloc<CLogic74PackageView>();
	pcRegister->Init(0, 0, ROT_East, "IC1", "LVC", false, "574");
	pcCircuit->Add(pcRegister);
	AddTestedPin(pcCircuit, pcRegister, "D0", "D", 8, pcFonts);
	AddTestedPin(pcCircuit, pcRegister, "Q0", "Q", 8, pcFonts);
	AddTestedPin(pcCircuit, pcRegister, "CP", "CLK", 1, pcFonts);
	AddTestedPin(pcCircuit, pcRegister, "OE", "~{OE}", 1, pcFonts);

	pcBuffers = NewMalloc<CLogic74PackageView>();
	pcBuffers->Init(60, 0, ROT_East, "IC2", "LVC", false, "2G125");
	pcCircuit->Add(pcBuffers);
	AddTestedPin(pcCircuit, pcBuffers, "1A", "A0", 1, pcFonts);
	AddTestedPin(pcCircuit, pcBuffers, "2A", "A1", 1, pcFonts);
	AddTestedPin(pcCircuit, pcBuffers, "1OE", "~{E0}", 1, pcFonts);
	AddTestedPin(pcCircuit, pcBuffers, "2OE", "~{E1}", 1, pcFonts);
	AddTestedPin(pcCircuit, pcBuffers, "1Y", "Y0", 1, pcFonts);
	AddTestedPin(pcCircuit, pcBuffers, "2Y", "Y1", 1, pcFonts);
	sPosition = pcBuffers->GetPortView("1Y")->GetGridPosition();
	pcPull = NewMalloc<CPullView>();
	pcPull->Init(sPosition.x, sPosition.y, ROT_East, "R1", 10000.0f, PD_Up, 3.3f);
	pcPull->SetCapacitance(20e-12f);
	pcCircuit->Add(pcPull);
	sPull = pcPull->GetPortView((size)0)->GetGridPosition();
	pcCircuit->AddTraces(sPull.x, sPull.y, sPosition.x, sPosition.y);
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The names of szPins with commas between are szExpected.
//
//////////////////////////////////////////////////////////////////////////
static void AssertTestPins(const char* szPins, const char* szExpected)
{
	CArrayChars	aszNames;
	CChars		sz;

	aszNames.Init();
	GetCircuitTestPins(szPins, &aszNames);
	sz.Init();
	aszNames.Join(&sz, ",");
	AssertString(szExpected, sz.Text());
	sz.Kill();
	aszNames.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestPins(void)
{
	AssertTestPins("~{CE}", "~{CE}");
	AssertTestPins("A0..A3", "A0,A1,A2,A3");
	AssertTestPins("A3..A0", "A0,A1,A2,A3");
	AssertTestPins("AD8..AD11", "AD8,AD9,AD10,AD11");
	AssertTestPins("A10..A12", "A10,A11,A12");
	AssertTestPins("~{Main}1..~{Main}2", "~{Main}1,~{Main}2");
	AssertTestPins("1A7..1A8", "1A7,1A8");
	AssertTestPins("D0_{IN}..D1_{IN}", "D0_{IN},D1_{IN}");
	AssertTestPins("~{E0}..~{E1}", "~{E0},~{E1}");

	//Not a bus, so no pin has the name.
	AssertTestPins("A..B", "A..B");
	AssertTestPins("A0..B3", "A0..B3");
	AssertTestPins("A0..A64", "A0..A64");
	AssertTestPins("..", "..");
}


//////////////////////////////////////////////////////////////////////////
//
// The cell, of so many pins, says szCell's kind and value, and looks at
// uiCare's bits.
//
//////////////////////////////////////////////////////////////////////////
static void AssertTestCell(ECircuitTestCell eCell, uint64 uiValue, uint64 uiCare, const char* szCell, size uiPins)
{
	SCircuitTestCell	sCell;
	CChars				szError;

	szError.Init();
	AssertTrue(sCell.Parse(szCell, uiPins, &szError));
	AssertInt(eCell, sCell.eCell);
	AssertLong(uiValue, sCell.uiValue);
	AssertLong(uiCare, sCell.uiCare);
	AssertString("", szError.Text());
	szError.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertTestCellError(const char* szExpected, const char* szCell, size uiPins)
{
	SCircuitTestCell	sCell;
	CChars				szError;

	szError.Init();
	AssertFalse(sCell.Parse(szCell, uiPins, &szError));
	AssertInt(CTC_Same, sCell.eCell);
	AssertString(szExpected, szError.Text());
	szError.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestCells(void)
{
	AssertTestCell(CTC_Same, 0, 0, "", 1);
	AssertTestCell(CTC_Same, 0, 0, ".", 8);
	AssertTestCell(CTC_Drive, 0, 1, "0", 1);
	AssertTestCell(CTC_Drive, 1, 1, "1", 1);
	AssertTestCell(CTC_Expect, 0, 1, "L", 1);
	AssertTestCell(CTC_Expect, 1, 1, "h", 1);
	AssertTestCell(CTC_Expect, 1, 1, "=1", 1);
	AssertTestCell(CTC_Clock, 0, 1, "C", 1);
	AssertTestCell(CTC_Floating, 0, 0, "Z", 16);
	AssertTestCell(CTC_LetGo, 0, 0, "X", 8);

	//C is a digit on a bus.
	AssertTestCell(CTC_Drive, 0xC, 0xF, "C", 4);
	AssertTestCell(CTC_Drive, 0x3F, 0xFF, "3f", 8);
	AssertTestCell(CTC_Expect, 0x0A, 0xFF, "=A", 8);
	AssertTestCell(CTC_Expect, 0x305, 0xF0F, "=3X5", 12);
	AssertTestCell(CTC_Expect, 0x1, 0x3, "=1", 2);
	AssertTestCell(CTC_Drive, 0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL, "FFFFFFFFFFFFFFFF", 64);

	AssertTestCellError("2 isn't 0, 1, L, H, Z, X or C", "2", 1);
	AssertTestCellError("4 isn't a value in hex for 2 pins, nor one after an =, Z or X", "4", 2);
	AssertTestCellError("100 isn't a value in hex for 8 pins, nor one after an =, Z or X", "100", 8);
	AssertTestCellError("3X isn't a value in hex for 8 pins, nor one after an =, Z or X", "3X", 8);
	AssertTestCellError("= isn't a value in hex for 8 pins, nor one after an =, Z or X", "=", 8);
}


//////////////////////////////////////////////////////////////////////////
//
// Its columns are "D, CLK, ~{OE}, Q" and then "A0..A1, ~{E0}, ~{E1}, Y0,
// Y1".
//
//////////////////////////////////////////////////////////////////////////
static void InitRegisterTest(SCircuitTest* psTest, const char* szName)
{
	psTest->Init(szName, "Register");
	psTest->AddColumn("D");
	psTest->AddColumn("CLK");
	psTest->AddColumn("~{OE}");
	psTest->AddColumn("Q");
	psTest->AddColumn("A0..A1");
	psTest->AddColumn("~{E0}");
	psTest->AddColumn("~{E1}");
	psTest->AddColumn("Y0");
	psTest->AddColumn("Y1");
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertTestRow(CCircuitTestRun* pcRun, size uiRow, ECircuitTestResult eResult, const char* szWrong)
{
	CChars	sz;

	AssertInt(eResult, pcRun->GetResult(uiRow)->eResult);
	sz.Init();
	pcRun->AppendWrong(&sz, uiRow);
	AssertString(szWrong, sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A test whose every row is right: the register clocked and read, its bus
// driven and then let go, a floating output, one that a pull takes high, and
// pins left as they were.  The simulation has nothing of the run's left in it.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestPasses(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	CCircuitTestRun			cRun;
	CCircuitView*			pcCircuit;
	CCircuitSimulation*		pcSimulation;
	size					uiPassives;
	size					uiChips;
	size					i;

	sTest.Init(true);
	pcCircuit = AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Register"));
	pcSimulation = sTest.pEditor->GetSimulation();
	uiPassives = pcSimulation->GetCircuit()->NumPassives();
	uiChips = pcSimulation->GetCircuit()->NumIntegratedCircuits();

	InitRegisterTest(&sTable, "Works");
	AssertNotNull(sTable.AddRow("5A 0 1 Z 0 1 1 Z Z"));
	AssertNotNull(sTable.AddRow(". C 0 =5A 2 . 0 H H"));
	AssertNotNull(sTable.AddRow("FF . . =5A . 0 . L ."));
	AssertNotNull(sTable.AddRow(". C . =FX . 1 . H =1"));
	AssertNotNull(sTable.AddRow(". . 1 Z 1 0 1 H Z"));
	AssertNull(sTable.AddRow("1 2 3"));
	AssertSize(5, sTable.asRows.NumElements());

	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), pcSimulation);
	AssertString("", cRun.GetError());
	AssertTrue(cRun.CanRun());
	AssertInt(CTRS_NotRun, cRun.GetResult());

	//A row, and it stops; then the rest.
	cRun.RunTo(1);
	AssertTrue(cRun.IsRunning());
	while (cRun.Step(1))
	{
	}
	AssertSize(1, cRun.NumRowsRun());
	AssertInt(CTRS_Passed, cRun.GetResult((size)0)->eResult);
	AssertInt(CTRS_NotRun, cRun.GetResult((size)1)->eResult);
	AssertInt(CTRS_NotRun, cRun.GetResult());
	AssertString("Z", cRun.GetResult((size)0)->asReads.Get(3)->szRead.Text());
	AssertString("", cRun.GetResult((size)0)->asReads.Get(0)->szRead.Text());
	cRun.RunAll();
	for (i = 0; i < 5; i++)
	{
		AssertTestRow(&cRun, i, CTRS_Passed, "");
	}
	AssertInt(CTRS_Passed, cRun.GetResult());
	AssertString("5A", cRun.GetResult((size)1)->asReads.Get(3)->szRead.Text());
	AssertString("FF", cRun.GetResult((size)3)->asReads.Get(3)->szRead.Text());
	AssertString("1", cRun.GetResult((size)3)->asReads.Get(8)->szRead.Text());
	cRun.Kill();
	AssertSize(uiPassives, pcSimulation->GetCircuit()->NumPassives());
	AssertSize(uiChips, pcSimulation->GetCircuit()->NumIntegratedCircuits());
	pcSimulation->GetTimeline()->Run();

	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What is wrong is told for each row, and the table goes on.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestFails(void)
{
	SEditorTest		sTest;
	SCircuitTest	sTable;
	CCircuitTestRun	cRun;
	CCircuitView*	pcCircuit;

	sTest.Init(true);
	pcCircuit = AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Register"));
	InitRegisterTest(&sTable, "Fails");
	sTable.AddRow("12 C 0 =13 1 0 0 L H");
	sTable.AddRow(". . . =1X . . . H L");
	sTable.AddRow(". . 1 =12 . 1 1 Z L");
	sTable.AddRow(". . 0 Z . 0 0 Z .");
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	cRun.RunAll();
	AssertTestRow(&cRun, 0, CTRS_Failed, "Q is 12 and should be 13, Y0 is 1 and should be L, Y1 is 0 and should be H");
	AssertTestRow(&cRun, 1, CTRS_Passed, "");
	AssertTestRow(&cRun, 2, CTRS_Failed, "Q is ZZ and should be 12, Y1 is Z and should be L");
	AssertTestRow(&cRun, 3, CTRS_Failed, "Q is 12 and should be Z, Y0 is 1 and should be Z");
	AssertInt(CTRS_Failed, cRun.GetResult());
	cRun.Kill();
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// With a clock that runs a row never settles, and needs a time.  A row is
// looked at when its time is up, though that's before the register's output
// has changed.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestTimes(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	CCircuitTestRun			cRun;
	CCircuitView*			pcCircuit;
	CClockView*				pcClock;
	int64					iTime;

	sTest.Init(true);
	pcCircuit = AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init(200, 0, ROT_East, "X1", "LVC", false, 10000000, false);
	pcCircuit->Add(pcClock);
	AssertTrue(sTest.pEditor->Simulate("Register"));
	InitRegisterTest(&sTable, "Times");
	sTable.AddRow("33 0 0 . . . . . .", NanosecondsToTime((int64)100));
	sTable.AddRow(". 1 . . . . . . .", NanosecondsToTime(1.0));
	sTable.AddRow(". . . =33 . . . . .", NanosecondsToTime((int64)30));
	sTable.AddRow("44 0 . . . . . . .", NanosecondsToTime((int64)30));
	sTable.AddRow(". C . =44 . . . . .", NanosecondsToTime((int64)90));
	sTable.AddRow(". . . =44 . . . . .");
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	cRun.RunTo(1);
	while (cRun.Step(10))
	{
	}
	iTime = sTest.pEditor->GetSimulation()->GetTime();
	cRun.RunTo(5);
	while (cRun.Step(10))
	{
	}
	AssertInt(CTRS_NotRun, cRun.GetResult());
	AssertTestRow(&cRun, 2, CTRS_Passed, "");
	AssertTestRow(&cRun, 4, CTRS_Passed, "");
	AssertFloat(151.0f, (float32)TimeToNanoseconds(sTest.pEditor->GetSimulation()->GetTime() - iTime), 1);
	cRun.RunAll();
	AssertTestRow(&cRun, 5, CTRS_Failed, "it hadn't settled, and has no time of its own");
	cRun.Kill();
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A test that can't run says every reason, and leaves the simulation as it
// was.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestErrors(void)
{
	SEditorTest		sTest;
	SCircuitTest	sTable;
	CCircuitTestRun	cRun;
	CCircuitView*	pcCircuit;

	sTest.Init(true);
	pcCircuit = AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Register"));
	InitRegisterTest(&sTable, "Errors");
	sTable.AddRow("123 2 0 =G0 . . . . .");
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertFalse(cRun.CanRun());
	AssertString("Row 1, D: 123 isn't a value in hex for 8 pins, nor one after an =, Z or X.\nRow 1, CLK: 2 isn't 0, 1, L, H, Z, X or C.\nRow 1, Q: =G0 isn't a value in hex for 8 pins, nor one after an =, Z or X.", cRun.GetError());
	cRun.RunAll();
	AssertSize(0, cRun.NumRowsRun());
	AssertInt(CTRS_Failed, cRun.GetResult());
	cRun.Kill();

	sTable.AddColumn("A1..A3");
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertString("A2 isn't a pin of the circuit.\nA3 isn't a pin of the circuit.", cRun.GetError());
	cRun.Kill();
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The file's test szName has szCells in its row uiRow.
//
//////////////////////////////////////////////////////////////////////////
static void AssertFileTest(SProjectFile* psFile, const char* szName, const char* szCircuit, size uiRow, const char* szCells)
{
	SCircuitTest*	psTest;
	CChars			sz;

	psTest = psFile->cTests.FindTest(szName);
	AssertNotNull(psTest);
	AssertString(szCircuit, psTest->szCircuit.Text());
	sz.Init();
	psTest->asRows.Get(uiRow)->aszCells.Join(&sz, "|");
	AssertString(szCells, sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Tests are saved in the file and loaded from it, and saved again the same.
// They follow their circuit's name, and are kept by undo.  Two of one name in
// a file are an error.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestFiles(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	SCircuitTest*			psTest;
	Ptr<CCircuitEditor>		pEditor;
	SProjectFile*			psFile;
	CCircuitTests			cTests;
	CArrayChars				aszGone;
	CFileUtil				cFileUtil;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "Tested");
	pEditor = sTest.pEditor;
	AddTestedCircuit(&pEditor, &sTest.pFonts);
	AssertTrue(pEditor->Simulate("Register"));
	InitRegisterTest(&sTable, "Works");
	sTable.asColumns.Get(0)->fVolts = 5.0f;
	sTable.AddRow("5A 0 1 Z 0 1 1 Z Z", 0, "Nothing \"driven\" & <off>");
	sTable.AddRow(". C 0 =5A . . 0 H H", NanosecondsToTime(2.5));
	pEditor->SetTest(pEditor->GetCircuits()->GetOwnFile(), &sTable);
	sTable.szName.Set("Other");
	pEditor->SetTest(pEditor->GetCircuits()->GetOwnFile(), &sTable);
	AssertTrue(pEditor->Save(TESTED_FILE));

	pEditor->RemoveTest(pEditor->GetCircuits()->GetOwnFile(), "Works");
	AssertSize(1, pEditor->GetCircuits()->GetOwnFile()->cTests.NumTests());
	AssertTrue(pEditor->Undo());
	AssertSize(2, pEditor->GetCircuits()->GetOwnFile()->cTests.NumTests());

	AssertTrue(pEditor->Load(TESTED_FILE));
	psFile = pEditor->GetCircuits()->GetOwnFile();
	AssertSize(2, psFile->cTests.NumTests());
	AssertFileTest(psFile, "Works", "Register", 0, "5A|0|1|Z|0|1|1|Z|Z");
	AssertFileTest(psFile, "Works", "Register", 1, "|C|0|=5A|||0|H|H");
	psTest = psFile->cTests.FindTest("Works");
	AssertFloat(5.0f, psTest->asColumns.Get(0)->fVolts, 3);
	AssertFloat(3.3f, psTest->asColumns.Get(1)->fVolts, 3);
	AssertString("Nothing \"driven\" & <off>", psTest->asRows.Get(0)->szNote.Text());
	AssertLong(0, psTest->asRows.Get(0)->iTime);
	AssertLong(NanosecondsToTime(2.5), psTest->asRows.Get(1)->iTime);
	AssertTrue(pEditor->Save(TESTED_SAVED_FILE));
	AssertFile(TESTED_FILE, TESTED_SAVED_FILE);

	AssertTrue(pEditor->RenameCircuit("Register", "Latch"));
	AssertFileTest(pEditor->GetCircuits()->GetOwnFile(), "Works", "Latch", 1, "|C|0|=5A|||0|H|H");

	//A circuit's tests go to its new file with it, and one of the same name there is replaced.
	psFile = pEditor->GetCircuits()->GetOwnFile();
	cTests.Init();
	psTest = psFile->cTests.FindTest("Other");
	psTest->szCircuit.Set("Buffer");
	psTest->SetCell(0, 0, "77");
	cTests.Set(psFile->cTests.FindTest("Works"));
	psFile->cTests.MoveCircuit("Buffer", &cTests);
	AssertSize(1, psFile->cTests.NumTests());
	AssertSize(2, cTests.NumTests());
	AssertString("77", cTests.FindTest("Other")->asRows.Get(0)->aszCells.GetText(0));
	aszGone.Init();
	GetTestsGone(pEditor->GetCircuits(), psFile, &aszGone);
	AssertSize(0, aszGone.NumElements());
	psFile->cTests.GetTest(0)->asColumns.Get(1)->szPins.Set("CLK0..CLK1");
	psFile->cTests.Set(cTests.FindTest("Other"));
	GetTestsGone(pEditor->GetCircuits(), psFile, &aszGone);
	AssertSize(3, aszGone.NumElements());
	AssertString("Test Works: CLK0 isn't a pin of the circuit.", aszGone.GetText(0));
	AssertString("Test Works: CLK1 isn't a pin of the circuit.", aszGone.GetText(1));
	AssertString("Test Other: there is no circuit Buffer.", aszGone.GetText(2));
	aszGone.Kill();
	AssertTrue(psFile->cTests.Remove("Other"));
	psFile->cTests.MoveCircuit("Latch", &cTests);
	AssertSize(0, psFile->cTests.NumTests());
	AssertSize(2, cTests.NumTests());
	AssertFalse(cTests.Remove("Third"));
	cTests.Kill();

	sTable.Kill();
	pEditor = NULL;
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Rows and columns added and taken away.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestChanges(void)
{
	SCircuitTest	sTable;
	SCircuitTest	sCopy;

	sTable.Init("Table", "Register");
	sTable.AddColumn("A");
	sTable.AddColumn("B", 5.0f);
	sTable.AddRow("1 L", 100, "First");
	sTable.AddRow("0 H");
	sTable.AddColumn("C");
	AssertSize(3, sTable.asRows.Get(1)->aszCells.NumElements());
	AssertString("", sTable.asRows.Get(1)->aszCells.GetText(2));
	sTable.SetCell(1, 2, "Z");
	sTable.InsertRow(1);
	AssertSize(3, sTable.asRows.NumElements());
	AssertString("", sTable.asRows.Get(1)->aszCells.GetText(0));
	AssertString("Z", sTable.asRows.Get(2)->aszCells.GetText(2));
	sTable.RemoveColumn(0);
	AssertString("B", sTable.asColumns.Get(0)->szPins.Text());
	AssertString("L", sTable.asRows.Get(0)->aszCells.GetText(0));
	AssertString("H", sTable.asRows.Get(2)->aszCells.GetText(0));
	sTable.RemoveRow(1);
	AssertString("H", sTable.asRows.Get(1)->aszCells.GetText(0));

	sCopy.Init(&sTable);
	sTable.Kill();
	AssertSize(2, sCopy.asColumns.NumElements());
	AssertFloat(5.0f, sCopy.asColumns.Get(0)->fVolts, 3);
	AssertSize(2, sCopy.asRows.NumElements());
	AssertLong(100, sCopy.asRows.Get(0)->iTime);
	AssertString("First", sCopy.asRows.Get(0)->szNote.Text());
	AssertString("Z", sCopy.asRows.Get(1)->aszCells.GetText(1));
	sCopy.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTests(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestCircuitTestPins();
	TestCircuitTestCells();
	TestCircuitTestChanges();
	TestCircuitTestPasses();
	TestCircuitTestFails();
	TestCircuitTestTimes();
	TestCircuitTestErrors();
	TestCircuitTestFiles();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

