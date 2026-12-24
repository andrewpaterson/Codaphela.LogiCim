#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/Number.h"
#include "BaseLib/TextFile.h"
#include "BaseLib/XMLWriter.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/ResetSupervisorPins.h"
#include "MicroprocessorLib/SignalWatch.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitSignalFaults.h"
#include "LogicimLib/CircuitTest.h"
#include "LogicimLib/CircuitTestFiles.h"
#include "LogicimLib/CircuitTestRun.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/ContactSwitchView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/MemoryView.h"
#include "LogicimLib/PowerSwitchView.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimLib/PullView.h"
#include "LogicimLib/RCFilterView.h"
#include "LogicimLib/ResetSupervisorView.h"
#include "LogicimLib/SegmentDisplayView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "LogicimLib/SwitchDebouncerView.h"
#include "LogicimLib/ValueView.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertFile.h"
#include "TestEditor.h"


#define TESTED_FILE			"Output" _FS_ "Tested" _FS_ "Tested.xml"
#define TESTED_FOLDER		"Output" _FS_ "TestedFolder"
#define TESTED_SAVED_FILE	"Output" _FS_ "Tested" _FS_ "Saved.xml"
#define TESTED_CONTENTS		"Output" _FS_ "Tested" _FS_ "Rom.bin"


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
//
//////////////////////////////////////////////////////////////////////////
static void AddTestedInstance(CCircuitView* pcCircuit, const char* szName, CCircuitView* pcSubcircuit, int32 x, CCircuitFonts* pcFonts)
{
	CSubcircuitInstanceView*	pcInstance;

	pcInstance = NewMalloc<CSubcircuitInstanceView>();
	pcInstance->Init(x, 0, ROT_East, szName, "", pcSubcircuit, pcFonts);
	pcCircuit->Add(pcInstance);
}


//////////////////////////////////////////////////////////////////////////
//
// A "Board" with a reset supervisor, U1, a "Memory" of a flash of its own,
// and U2, a Register.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* AddTestedBoard(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*			pcCircuit;
	CCircuitView*			pcRegister;
	CMemoryView*			pcMemory;
	CResetSupervisorView*	pcSupervisor;
	SLogicBlockLayout		sLayout;

	pcRegister = AddTestedCircuit(pcEditor, pcFonts);
	pcCircuit = pcEditor->AddCircuit("Memory");
	sLayout.Init();
	pcMemory = NewMalloc<CMemoryView>();
	pcMemory->Init(0, 0, ROT_East, "IC1", "LVC", false, "SST39VF010-70-4I-NHE", "", &sLayout);
	pcCircuit->Add(pcMemory);
	AddTestedPin(pcCircuit, pcMemory, "A0", "A", 17, pcFonts);
	AddTestedPin(pcCircuit, pcMemory, "D0", "D", 8, pcFonts);
	AddTestedPin(pcCircuit, pcMemory, "CE", "~{CE}", 1, pcFonts);
	AddTestedPin(pcCircuit, pcMemory, "OE", "~{OE}", 1, pcFonts);
	AddTestedPin(pcCircuit, pcMemory, "WE", "~{WE}", 1, pcFonts);

	pcCircuit = pcEditor->AddCircuit("Board");
	AddTestedInstance(pcCircuit, "U1", pcEditor->GetCircuits()->Get("Memory"), 0, pcFonts);
	AddTestedInstance(pcCircuit, "U2", pcRegister, 60, pcFonts);
	pcSupervisor = NewMalloc<CResetSupervisorView>();
	pcSupervisor->Init(0, 60, ROT_East, "IC2", "LVC", false, 3.0f, NanosecondsToTime((int64)150000000));
	pcCircuit->Add(pcSupervisor);
	AddTestedPin(pcCircuit, pcSupervisor, RESET_SUPERVISOR_PIN_RESET, "~{Reset}", 1, pcFonts);
	AssertTrue(pcEditor->Simulate("Board"));
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The board's test can't be run, for szError.
//
//////////////////////////////////////////////////////////////////////////
static void AssertPartError(SEditorTest* psTest, CCircuitView* pcCircuit, const char* szPath, const char* szContents, int64 iResetTime, const char* szError)
{
	SCircuitTest	sTable;
	CCircuitTestRun	cRun;

	sTable.Init("Part", "Board");
	sTable.AddColumn("~{Reset}");
	sTable.AddRow("H");
	sTable.AddPart(szPath, szContents, iResetTime);
	cRun.Init(&sTable, pcCircuit, psTest->pEditor->GetViewPath(), psTest->pEditor->GetSimulation());
	AssertFalse(cRun.CanRun());
	AssertString(szError, cRun.GetError());
	cRun.Kill();
	sTable.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A test drives and reads the pins of circuits in its own, a memory in one
// of them holds the file it says and a reset supervisor's reset is as short.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestInside(void)
{
	SEditorTest		sTest;
	SCircuitTest	sTable;
	SCircuitTest	sPlain;
	CCircuitTestRun	cRun;
	CCircuitView*	pcCircuit;
	CTextFile		cContents;
	CFileUtil		cFileUtil;
	CArrayChars		aszPaths;
	CArrayInt		aiChanges;
	CChars			szPaths;

	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "Tested");
	cContents.Init("Rom");
	AssertTrue(cContents.Write(TESTED_CONTENTS));
	cContents.Kill();
	sTest.Init(true);
	pcCircuit = AddTestedBoard(&sTest.pEditor, &sTest.pFonts);

	sTable.Init("Inside", "Board");
	sTable.AddColumn("~{Reset}");
	sTable.AddColumn("U1/A");
	sTable.AddColumn("U1/D");
	sTable.AddColumn("U1/~{CE}");
	sTable.AddColumn("U1/~{OE}");
	sTable.AddColumn("U1/~{WE}");
	sTable.AddColumn("U2/A0..A1");
	sTable.AddColumn("U2/~{E0}..~{E1}");
	sTable.AddColumn("U2/Y1");
	sTable.AddRow("H 0 =52 0 0 1 2 0 H");
	sTable.AddRow("H 2 =6D . . . 1 . L");
	sTable.AddRow("H . Z . 1 . . 3 Z");
	sPlain.Init(&sTable);
	sTable.AddPart("U1/IC1", TESTED_CONTENTS, -1);
	sTable.AddPart("IC2", "", NanosecondsToTime((int64)1000));
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertString("", cRun.GetError());
	cRun.RunAll();
	AssertTestRow(&cRun, 0, CTRS_Passed, "");
	AssertTestRow(&cRun, 1, CTRS_Passed, "");
	AssertTestRow(&cRun, 2, CTRS_Passed, "");
	AssertTrue(cRun.GetResult((size)0)->iStarted < NanosecondsToTime((int64)20000));
	cRun.Kill();
	sTable.Kill();

	//The memory has what it's drawn with again, and the reset its own time.
	AssertTrue(sTest.pEditor->Simulate("Board"));
	sPlain.RemoveRow(2);
	sPlain.RemoveRow(1);
	cRun.Init(&sPlain, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	cRun.RunAll();
	AssertTestRow(&cRun, 0, CTRS_Failed, "U1/D is FF and should be 52");
	AssertTrue(cRun.GetResult((size)0)->iStarted > NanosecondsToTime((int64)150000000));
	cRun.Kill();
	sPlain.AddColumn("U1/Q0..Q1");
	sPlain.AddColumn("U3/A");
	cRun.Init(&sPlain, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertString("U1/Q0 isn't a pin of the circuit.\nU1/Q1 isn't a pin of the circuit.\nU3/A isn't a pin of the circuit.", cRun.GetError());
	cRun.Kill();
	sPlain.Kill();

	//The parts a test can have otherwise, the memory's in the circuit it's in.
	aszPaths.Init();
	aiChanges.Init();
	GetCircuitTestParts(pcCircuit, &aszPaths, &aiChanges);
	szPaths.Init();
	aszPaths.Join(&szPaths, ", ");
	AssertString("U1/IC1, IC2", szPaths.Text());
	AssertInt(CTC_Contents, aiChanges.GetValue(0));
	AssertInt(CTC_ResetTime, aiChanges.GetValue(1));
	szPaths.Kill();
	aiChanges.Kill();
	aszPaths.Kill();

	AssertPartError(&sTest, pcCircuit, "U3/IC1", TESTED_CONTENTS, -1, "Part U3/IC1: there is no such part.");
	AssertPartError(&sTest, pcCircuit, "U1/IC9", TESTED_CONTENTS, -1, "Part U1/IC9: there is no such part.");
	AssertPartError(&sTest, pcCircuit, "U1/IC1", "Output" _FS_ "None.bin", -1, "Part U1/IC1: its contents Output" _FS_ "None.bin couldn't be read.");
	AssertPartError(&sTest, pcCircuit, "U1/IC1", TESTED_CONTENTS, 10, "Part U1/IC1: a memory needs contents and no reset time.");
	AssertPartError(&sTest, pcCircuit, "IC2", TESTED_CONTENTS, -1, "Part IC2: a reset supervisor needs a reset time and no contents.");
	AssertPartError(&sTest, pcCircuit, "U2/IC1", "", 10, "Part U2/IC1: nothing of it can be changed.");
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What a test says of a part is set, changed to another kind and taken away,
// and what isn't a time leaves it as it was.
//
//////////////////////////////////////////////////////////////////////////
static void TestCircuitTestParts(void)
{
	SCircuitTest	sTable;
	CChars			sz;

	sTable.Init("Parts", "Board");
	sz.Init();
	AssertNull(sTable.FindPart("IC1"));
	AssertTrue(sTable.SetPart("IC1", CTC_Contents, "Test.bin", &sz));
	AssertTrue(sTable.SetPart("IC2", CTC_ResetTime, "2.5", &sz));
	AssertTrue(sTable.SetPart("IC3", CTC_DebounceTime, "100", &sz));
	AssertSize(3, sTable.asParts.NumElements());
	AssertInt(CTC_Contents, sTable.FindPart("IC1")->GetChange());
	AssertInt(CTC_ResetTime, sTable.FindPart("IC2")->GetChange());
	AssertInt(CTC_DebounceTime, sTable.FindPart("IC3")->GetChange());
	AssertLong(NanosecondsToTime(2.5), sTable.FindPart("IC2")->iResetTime);

	AssertTrue(sTable.SetPart("IC2", CTC_ResetTime, "0", &sz));
	AssertLong(0, sTable.FindPart("IC2")->iResetTime);
	AssertString("", sz.Text());
	AssertFalse(sTable.SetPart("IC2", CTC_ResetTime, "soon", &sz));
	AssertString("soon isn't a time in nanoseconds", sz.Text());
	AssertFalse(sTable.SetPart("IC2", CTC_ResetTime, "-1", &sz));
	AssertFalse(sTable.SetPart("IC2", CTC_ResetTime, "nan", &sz));
	AssertFalse(sTable.SetPart("IC3", CTC_DebounceTime, "0", &sz));
	AssertLong(0, sTable.FindPart("IC2")->iResetTime);

	AssertTrue(sTable.SetPart("IC2", CTC_ResetTime, "", &sz));
	AssertTrue(sTable.SetPart("IC2", CTC_ResetTime, "", &sz));
	AssertNull(sTable.FindPart("IC2"));
	AssertTrue(sTable.SetPart("IC3", CTC_Contents, "Other.bin", &sz));
	AssertLong(-1, sTable.FindPart("IC3")->iDebounceTime);
	sz.Clear();
	sTable.FindPart("IC3")->AppendText(&sz);
	AssertString("Other.bin", sz.Text());
	AssertSize(2, sTable.asParts.NumElements());
	sz.Kill();
	sTable.Kill();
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
	CTextFile				cSaved;
	CChars					szContents;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "Tested");
	pEditor = sTest.pEditor;
	AddTestedCircuit(&pEditor, &sTest.pFonts);
	AssertTrue(pEditor->Simulate("Register"));
	InitRegisterTest(&sTable, "Works");
	GetFullPath(&szContents, TESTED_CONTENTS);
	sTable.AddPart("IC1", szContents.Text(), -1);
	sTable.AddPart("IC2", "", NanosecondsToTime(2.5));
	sTable.AddPart("IC2", "", -1, NanosecondsToTime(1.5));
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
	AssertSize(3, psTest->asParts.NumElements());
	AssertLong(NanosecondsToTime(1.5), psTest->asParts.Get(2)->iDebounceTime);
	AssertLong(-1, psTest->asParts.Get(2)->iResetTime);
	AssertLong(-1, psTest->asParts.Get(1)->iDebounceTime);
	AssertString("IC1", psTest->asParts.Get(0)->szPath.Text());
	AssertString(szContents.Text(), psTest->asParts.Get(0)->szContents.Text());
	AssertLong(-1, psTest->asParts.Get(0)->iResetTime);
	AssertString("", psTest->asParts.Get(1)->szContents.Text());
	AssertLong(NanosecondsToTime(2.5), psTest->asParts.Get(1)->iResetTime);
	szContents.Kill();
	cSaved.Init();
	AssertTrue(cSaved.Read(TESTED_FILE));
	AssertNotNull(strstr(cSaved.Text(), "<Part path=\"IC1\" contents=\"Rom.bin\"/>"));
	AssertNotNull(strstr(cSaved.Text(), "<Part path=\"IC2\" resetTime=\"2.5\"/>"));
	AssertNotNull(strstr(cSaved.Text(), "<Part path=\"IC2\" debounceTime=\"1.5\"/>"));
	cSaved.Kill();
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
	psFile->cTests.GetTest(0)->asParts.Get(1)->szPath.Set("U3/IC1");
	psFile->cTests.Set(cTests.FindTest("Other"));
	GetTestsGone(pEditor->GetCircuits(), psFile, &aszGone);
	AssertSize(4, aszGone.NumElements());
	AssertString("Test Works: CLK0 isn't a pin of the circuit.", aszGone.GetText(0));
	AssertString("Test Works: CLK1 isn't a pin of the circuit.", aszGone.GetText(1));
	AssertString("Test Works: there is no part U3/IC1.", aszGone.GetText(2));
	AssertString("Test Other: there is no circuit Buffer.", aszGone.GetText(3));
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
// The columns that names with commas between are put in are szExpected.
//
//////////////////////////////////////////////////////////////////////////
static void AssertGroupedPins(const char* szNames, const char* szExpected)
{
	CArrayChars	aszNames;
	CArrayChars	aszColumns;
	CChars		sz;

	aszNames.Init();
	aszNames.Split(szNames, ',');
	aszColumns.Init();
	GroupCircuitTestPins(&aszNames, &aszColumns);
	sz.Init();
	aszColumns.Join(&sz, ",");
	AssertString(szExpected, sz.Text());
	sz.Kill();
	aszColumns.Kill();
	aszNames.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertColumnPins(CCircuitView* pcCircuit, const char* szPins, const char* szReason)
{
	CChars	szFound;

	szFound.Init();
	AssertBool(StrEmpty(szReason), CheckCircuitTestPins(pcCircuit, szPins, &szFound));
	AssertString(szReason, szFound.Text());
	szFound.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestColumns(void)
{
	SEditorTest		sTest;
	SCircuitTest	sTable;
	CCircuitView*	pcCircuit;
	CPinView*		pcPin;
	int32			i;

	AssertGroupedPins("CLK,D1,~{CE},D0,D2,D4", "CLK,D0..D2,~{CE},D4");
	AssertGroupedPins("A7,A8,A9,A10,A11", "A7..A11");
	AssertGroupedPins("D1_{IN},D1,D0,D0_{IN}", "D0_{IN}..D1_{IN},D0..D1");
	AssertGroupedPins("TC_{0..3},TC_{12..15},1A,2A,A01,A02", "TC_{0..3},TC_{12..15},1A,2A,A01,A02");
	AssertGroupedPins("", "");

	//A board's pin of no name but its connector's isn't a column.
	sTest.Init(true);
	pcCircuit = AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(300, 0, ROT_East, "J1-15", "LVC", false, 1, RADIX_Binary, &sTest.pFonts);
	pcPin->AddConnectorPin("J1", "15");
	pcCircuit->Add(pcPin);
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(300, 20, ROT_East, "J1-16", "LVC", false, 1, RADIX_Binary, &sTest.pFonts);
	pcCircuit->Add(pcPin);
	sTable.Init("Table", "Register");
	AddCircuitTestColumns(&sTable, pcCircuit);
	AssertSize(8, sTable.asColumns.NumElements());
	AssertString("D", sTable.asColumns.Get(0)->szPins.Text());
	AssertString("A0..A1", sTable.asColumns.Get(4)->szPins.Text());
	AssertString("~{E0}..~{E1}", sTable.asColumns.Get(5)->szPins.Text());
	AssertString("J1-16", sTable.asColumns.Tail()->szPins.Text());

	//Spaces would be more cells in the file.
	sTable.InsertRow(0);
	sTable.SetCell(0, 0, " 5 A");
	AssertString("5A", sTable.asRows.Get(0)->aszCells.GetText(0));
	sTable.Kill();

	AssertColumnPins(pcCircuit, "D", "");
	AssertColumnPins(pcCircuit, "~{E0}..~{E1}", "");
	AssertColumnPins(pcCircuit, "Nowhere", "Nowhere isn't a pin of the circuit.");
	AssertSize(8, GetCircuitTestWidth(pcCircuit, "D"));
	AssertSize(2, GetCircuitTestWidth(pcCircuit, "A0..A1"));
	AssertSize(0, GetCircuitTestWidth(pcCircuit, "Nowhere"));
	for (i = 0; i < 2; i++)
	{
		pcPin = NewMalloc<CPinView>();
		pcPin->Init(300, 40 + i * 20, ROT_East, (i == 0) ? "W0" : "W1", "LVC", false, RADIX_MAX_BIT_WIDTH, RADIX_Hexadecimal, &sTest.pFonts);
		pcCircuit->Add(pcPin);
	}
	AssertColumnPins(pcCircuit, "W0", "");
	AssertColumnPins(pcCircuit, "W0..W1", "W0..W1 is too many pins for a column.");
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The editor runs a test on a simulation of its circuit, whatever was being
// edited.  It ends at a change to the circuit or to a test, and as the
// simulation does.  A file saved meanwhile has no simulation.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestEditor(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	CCircuitEditor*			pcEditor;
	CCircuitView*			pcCircuit;
	SProjectFile*			psFile;
	CXMLWriter				cWriter;
	CArrayComponentViewPtr	apcDeleted;
	CArrayTraceViewPtr		apcNone;

	sTest.Init(true);
	pcEditor = &sTest.pEditor;
	pcCircuit = AddTestedCircuit(pcEditor, &sTest.pFonts);
	pcEditor->AddCircuit("Other");
	AssertTrue(pcEditor->Simulate("Other"));
	psFile = pcEditor->GetCircuits()->GetOwnFile();
	InitRegisterTest(&sTable, "Works");
	sTable.AddRow("5A 0 1 Z 0 1 1 Z Z");
	sTable.AddRow(". C 0 =5A 2 . 0 H H");
	pcEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Lost");
	sTable.szCircuit.Set("Nowhere");
	pcEditor->SetTest(psFile, &sTable);
	AssertFalse(pcEditor->StartTest(psFile, "Missing"));
	AssertFalse(pcEditor->StartTest(psFile, "Lost"));
	AssertNull(pcEditor->GetTestRun());

	AssertTrue(pcEditor->StartTest(psFile, "Works"));
	AssertPointer(pcCircuit, pcEditor->GetCircuit());
	pcEditor->GetTestRun()->RunTo(1);
	while (pcEditor->GetTestRun()->Step(100))
	{
	}
	AssertInt(CTRS_Passed, pcEditor->GetTestRun()->GetResult((size)0)->eResult);
	cWriter.Init();
	pcEditor->SaveXML(&cWriter);
	AssertNull(strstr(cWriter.GetText(), "<Simulation"));
	cWriter.Kill();
	pcEditor->GetTestRun()->RunAll();
	AssertInt(CTRS_Passed, pcEditor->GetTestRun()->GetResult());

	//Its own simulation runs on without it.
	pcEditor->EndTest();
	AssertNull(pcEditor->GetTestRun());
	pcEditor->GetSimulation()->GetTimeline()->Run();
	cWriter.Init();
	pcEditor->SaveXML(&cWriter);
	AssertNotNull(strstr(cWriter.GetText(), "<Simulation"));
	cWriter.Kill();

	AssertTrue(pcEditor->StartTest(psFile, "Works"));
	pcEditor->RemoveTest(psFile, "Lost");
	AssertNull(pcEditor->GetTestRun());

	//Another name, that no other test has, and undone.
	pcEditor->SetTest(psFile, &sTable);
	AssertFalse(pcEditor->RenameTest(psFile, "Works", "Lost"));
	AssertFalse(pcEditor->RenameTest(psFile, "Missing", "Found"));
	AssertTrue(pcEditor->RenameTest(psFile, "Lost", "Found"));
	AssertNull(psFile->cTests.FindTest("Lost"));
	AssertString("Nowhere", psFile->cTests.FindTest("Found")->szCircuit.Text());
	AssertTrue(pcEditor->Undo());
	psFile = pcEditor->GetCircuits()->GetOwnFile();
	AssertNull(psFile->cTests.FindTest("Found"));
	AssertNotNull(psFile->cTests.FindTest("Lost"));
	pcCircuit = pcEditor->GetCircuits()->Get(psFile, "Register");

	//A pin that it drives is deleted.
	AssertTrue(pcEditor->StartTest(psFile, "Works"));
	pcEditor->GetTestRun()->RunAll();
	apcDeleted.Init();
	apcNone.Init();
	apcDeleted.Add(pcCircuit->GetComponent(pcCircuit->NumComponents() - 2));
	pcEditor->DeleteViews(&apcDeleted, &apcNone);
	apcNone.Kill();
	apcDeleted.Kill();
	AssertNull(pcEditor->GetTestRun());
	pcEditor->PushUndo(false);
	AssertTrue(pcEditor->Undo());
	AssertTrue(pcEditor->StartTest(pcEditor->GetCircuits()->GetOwnFile(), "Works"));
	AssertTrue(pcEditor->GetTestRun()->CanRun());

	//Left on it as the editor goes.
	pcEditor->GetTestRun()->RunAll();
	AssertInt(CTRS_Passed, pcEditor->GetTestRun()->GetResult());
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The tests of each file under a folder, and the report of them.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestFolder(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	SProjectFile*			psFile;
	Ptr<CCircuitTestFiles>	pFiles;
	CFileUtil				cFileUtil;
	CTextFile				cBroken;
	SLogConfig				sLogConfig;
	CChars					sz;

	sTest.Init(true);
	cFileUtil.RemoveDir(TESTED_FOLDER);
	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir(TESTED_FOLDER);
	cFileUtil.MakeDir(TESTED_FOLDER _FS_ "Boards");
	AddTestedCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Register"));
	AssertTrue(sTest.pEditor->Save(TESTED_FOLDER _FS_ "No Tests.xml"));
	psFile = sTest.pEditor->GetCircuits()->GetOwnFile();
	InitRegisterTest(&sTable, "Works");
	sTable.AddRow("5A 0 1 Z 0 1 1 Z Z");
	sTable.AddRow(". C 0 =5A 2 . 0 H H");
	sTest.pEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Mistaken");
	sTable.SetCell(1, 3, "=5B");
	sTable.AddRow(". . 1 Z . . . H L", 0, "let go");
	sTest.pEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Pinless");
	sTable.asColumns.Get(0)->szPins.Set("E");
	sTable.SetCell(1, 1, "2");
	sTest.pEditor->SetTest(psFile, &sTable);
	AssertTrue(sTest.pEditor->Save(TESTED_FOLDER _FS_ "Boards" _FS_ "Register.xml"));
	sTest.pEditor->RemoveTest(psFile, "Mistaken");
	sTest.pEditor->RemoveTest(psFile, "Pinless");
	AssertTrue(sTest.pEditor->Save(TESTED_FOLDER _FS_ "Register.xml"));
	cBroken.Init("<Logicim version=\"2\"><Test name=\"Broken\"></Logicim>");
	AssertTrue(cBroken.Write(TESTED_FOLDER _FS_ "Broken.xml"));
	cBroken.Kill();

	pFiles = OTMallocHeldByRoot<CCircuitTestFiles>(TESTED_FOLDER, &sTest.cFamilies, sTest.pFonts);
	AssertSize(3, pFiles->NumFiles());
	sz.Init();
	AssertSize(0, pFiles->GetDone(&sz));
	AssertString("Boards" _FS_ "Register.xml", sz.Text());
	AssertTrue(pFiles->Step(100));
	sz.Clear();
	AssertSize(0, pFiles->GetDone(&sz));
	AssertString("Boards" _FS_ "Register.xml: Mistaken", sz.Text());
	sLogConfig = gcLogger.SetSilent();
	pFiles->RunAll();
	gcLogger.SetConfig(&sLogConfig);
	sz.Clear();
	AssertSize(3, pFiles->GetDone(&sz));
	AssertString("", sz.Text());
	AssertSize(2, pFiles->NumPassed());
	AssertSize(1, pFiles->NumFailed());
	AssertSize(2, pFiles->NumNotRun());
	pFiles->AppendReport(&sz);
	AssertString(
		"Tests: 2 passed, 1 failed, 2 couldn't be run.\n"
		"\n"
		"Failed\n"
		"Boards" _FS_ "Register.xml: Mistaken\n"
		"    Row 2: Q is 5A and should be 5B\n"
		"    Row 3, let go: Y1 is 1 and should be L\n"
		"\n"
		"Couldn't be run\n"
		"Boards" _FS_ "Register.xml: Pinless\n"
		"    E isn't a pin of the circuit.\n"
		"Broken.xml\n"
		"    the file couldn't be read.\n"
		"\n"
		"Passed\n"
		"Boards" _FS_ "Register.xml: Works\n"
		"Register.xml: Works\n", sz.Text());
	sz.Kill();
	ORoot()->Remove(pFiles);
	pFiles = NULL;

	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Two buffers' outputs on one net, the first's enable driven by a third, that
// has an enable of its own, and pins on all but those.
//
//////////////////////////////////////////////////////////////////////////
static void AddFightingCircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*			pcCircuit;
	CLogic74PackageView*	apcBuffers[3];
	const char*				aszNames[] = { "IC10", "IC2", "IC3" };
	SInt32Vec2				sFrom;
	SInt32Vec2				sTo;
	CChars					szPin;
	size					i;

	pcCircuit = pcEditor->AddCircuit("Fight");
	for (i = 0; i < 3; i++)
	{
		apcBuffers[i] = NewMalloc<CLogic74PackageView>();
		apcBuffers[i]->Init((int32)i * 60, 0, ROT_East, aszNames[i], "LVC", false, "1G125");
		apcBuffers[i]->SetSchematicSymbol(aszNames[i]);
		apcBuffers[i]->AddSchematicPin("A", "2");
		apcBuffers[i]->AddSchematicPin("OE", "1");
		apcBuffers[i]->AddSchematicPin("Y", "4");
		pcCircuit->Add(apcBuffers[i]);
		szPin.Init("A");
		szPin.Append(i);
		AddTestedPin(pcCircuit, apcBuffers[i], "A", szPin.Text(), 1, pcFonts);
		szPin.Kill();
		if (i > 0)
		{
			szPin.Init("E");
			szPin.Append(i);
			AddTestedPin(pcCircuit, apcBuffers[i], "OE", szPin.Text(), 1, pcFonts);
			szPin.Kill();
		}
	}
	apcBuffers[1]->AddSeriesResistor("Y", 220.0f);
	sFrom = apcBuffers[0]->GetPortView("Y")->GetGridPosition();
	sTo = apcBuffers[1]->GetPortView("Y")->GetGridPosition();
	pcCircuit->AddTraces(sFrom.x, sFrom.y, sFrom.x, sFrom.y - 40);
	pcCircuit->AddTraces(sFrom.x, sFrom.y - 40, sTo.x, sTo.y - 40);
	pcCircuit->AddTraces(sTo.x, sTo.y - 40, sTo.x, sTo.y);
	sFrom = apcBuffers[2]->GetPortView("Y")->GetGridPosition();
	sTo = apcBuffers[0]->GetPortView("OE")->GetGridPosition();
	pcCircuit->AddTraces(sFrom.x, sFrom.y, sFrom.x, sFrom.y + 60);
	pcCircuit->AddTraces(sFrom.x, sFrom.y + 60, sTo.x, sTo.y + 60);
	pcCircuit->AddTraces(sTo.x, sTo.y + 60, sTo.x, sTo.y);
}


//////////////////////////////////////////////////////////////////////////
//
// Puts the part's port on the circuit's pin.
//
//////////////////////////////////////////////////////////////////////////
static void AddAtTestedPin(CCircuitView* pcCircuit, CComponentView* pcPart, CPortView* pcPort, const char* szPin)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	SInt32Vec2					sPin;
	SInt32Vec2					sPort;
	size						i;

	apcPins.Init();
	GetCircuitPinViews(pcCircuit, &apcPins);
	for (i = 0; (i < apcPins.NumElements()) && (strcmp(apcPins.GetPtr(i)->GetName(), szPin) != 0); i++)
	{
	}
	AssertTrue(i < apcPins.NumElements());
	sPin = apcPins.GetPtr(i)->GetPortView((size)0)->GetGridPosition();
	sPort = pcPort->GetGridPosition();
	pcPart->SetPosition(sPin.x - sPort.x, sPin.y - sPort.y);
	pcCircuit->Add(pcPart);
	apcPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The signals of a test that starts by letting its circuit run are watched
// from the end of the reset: here two outputs that the reset had on go off,
// one a gate after the other.  One that drives a pin first waits until that is
// over.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestLeftToRun(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	CCircuitTestRun			cRun;
	CCircuitView*			pcCircuit;
	CResetSupervisorView*	pcSupervisor;
	CPullView*				pcPull;
	const char*				aszPulled[] = { "A0", "A1", "E2" };
	size					i;

	sTest.Init(true);
	AddFightingCircuit(&sTest.pEditor, &sTest.pFonts);
	pcCircuit = sTest.pEditor->GetCircuits()->Get("Fight");
	for (i = 0; i < 3; i++)
	{
		pcPull = NewMalloc<CPullView>();
		pcPull->Init(0, 0, ROT_East, "R1", 10000.0f, (i == 0) ? PD_Up : PD_Down, 3.3f);
		AddAtTestedPin(pcCircuit, pcPull, pcPull->GetPortView((size)0), aszPulled[i]);
	}
	for (i = 0; i < 2; i++)
	{
		pcSupervisor = NewMalloc<CResetSupervisorView>();
		pcSupervisor->Init(0, 0, ROT_East, "IC4", "LVC", false, 3.0f, NanosecondsToTime((int64)1000));
		AddAtTestedPin(pcCircuit, pcSupervisor, pcSupervisor->GetPortView(RESET_SUPERVISOR_PIN_RESET), (i == 0) ? "A2" : "E1");
	}

	for (i = 0; i < 3; i++)
	{
		AssertTrue(sTest.pEditor->Simulate("Fight"));
		sTable.Init("Run", "Fight");
		sTable.AddColumn("A0");
		sTable.AddRow((i == 1) ? "1" : ".", (i == 2) ? 0 : NanosecondsToTime((int64)200));
		cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
		AssertString("", cRun.GetError());
		cRun.RunAll();
		AssertSize((i == 0) ? 1 : 0, cRun.GetSignalWatch()->NumFights());
		cRun.Kill();
		sTable.Kill();
	}
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What the signals of a circuit from a schematic did as its tests ran, each
// told of once, at the part and pin that the schematic has, where it was
// longest.  Those of a circuit from none are by its own file.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestSignalFaults(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	SProjectFile*			psFile;
	Ptr<CCircuitTestFiles>	pFiles;
	CFileUtil				cFileUtil;
	CArrayChars				aszFiles;
	SCircuitSignalFault*	psFault;
	size					i;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	AddFightingCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Fight"));
	psFile = sTest.pEditor->GetCircuits()->GetOwnFile();
	sTable.Init("Both", "Fight");
	sTable.AddColumn("A0");
	sTable.AddColumn("A1");
	sTable.AddColumn("A2");
	sTable.AddColumn("E1");
	sTable.AddColumn("E2");
	sTable.AddRow("1 0 0 1 0");
	sTable.AddRow("1 0 0 0 0");
	sTable.AddRow("1 0 1 0 0");
	sTest.pEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Longer");
	sTable.AddRow("1 0 0 0 0", NanosecondsToTime((int64)100));
	sTable.AddRow("1 0 0 1 1", NanosecondsToTime((int64)50));
	sTest.pEditor->SetTest(psFile, &sTable);
	aszFiles.Init();
	for (i = 0; i < 2; i++)
	{
		aszFiles.Add((i == 0) ? "Output" _FS_ "Fight.xml" : "Output" _FS_ "Converted Fight.xml");
		AssertTrue(sTest.pEditor->Save(aszFiles.GetText(i)));
		psFile->sSource.szSchematic.Set("Fight.kicad_sch");
	}

	pFiles = OTMallocHeldByRoot<CCircuitTestFiles>(&aszFiles, &sTest.cFamilies, sTest.pFonts);
	AssertSize(2, pFiles->NumFiles());
	pFiles->RunAll();
	AssertSize(4, pFiles->NumPassed());
	AssertSize(4, pFiles->GetSignalFaults()->NumFaults());
	AssertString(aszFiles.GetText(0), pFiles->GetSignalFaults()->GetFault(0)->szSchematic.Text());
	AssertString(aszFiles.GetText(0), pFiles->GetSignalFaults()->GetFault(1)->szSchematic.Text());

	psFault = pFiles->GetSignalFaults()->GetFault(2);
	AssertInt(CSF_Fight, psFault->eFault);
	AssertTrue(psFault->szSchematic.EndsWith("Fight.kicad_sch"));
	AssertString("", psFault->sPin.szPlace.Text());
	AssertString("IC2", psFault->sPin.szPart.Text());
	AssertString("IC2", psFault->sPin.szSymbol.Text());
	AssertString("4", psFault->sPin.szPin.Text());
	AssertString("IC10", psFault->sOther.szPart.Text());
	AssertFloat(220.0f, psFault->fOhms, 1);
	AssertFalse(psFault->bAssumed);
	AssertSize(1, psFault->aszPins.NumElements());
	AssertString("Both", psFault->szTest.Text());
	AssertSize(1, psFault->uiRow);
	AssertLong(SIGNAL_LASTING, psFault->iLongest);

	psFault = pFiles->GetSignalFaults()->GetFault(3);
	AssertInt(CSF_Floating, psFault->eFault);
	AssertString("IC10", psFault->sPin.szPart.Text());
	AssertString("1", psFault->sPin.szPin.Text());
	AssertString("", psFault->sOther.szPart.Text());
	AssertString("Longer", psFault->szTest.Text());
	AssertSize(4, psFault->uiRow);
	AssertTrue((TimeToNanoseconds(psFault->iLongest) > 40) && (TimeToNanoseconds(psFault->iLongest) < 51));

	aszFiles.Kill();
	ORoot()->Remove(pFiles);
	pFiles = NULL;
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A clock that's too short is told of with the row that has it, and what can't
// be told apart: inputs that are only too close as a row drives both, and a
// chip whose times aren't known.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestSignalTimes(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	Ptr<CCircuitTestFiles>	pFiles;
	CCircuitSignalFaults*	pcFaults;
	CCircuitView*			pcCircuit;
	CLogic74PackageView*	apcRegisters[2];
	CRCFilterView*			pcFilter;
	CFileUtil				cFileUtil;
	CArrayChars				aszFiles;
	SCircuitSignalFault*	psFault;
	SProjectFile*			psFile;
	size					i;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	pcCircuit = sTest.pEditor->AddCircuit("Times");
	for (i = 0; i < 2; i++)
	{
		apcRegisters[i] = NewMalloc<CLogic74PackageView>();
		apcRegisters[i]->Init((int32)i * 80, 0, ROT_East, (i == 0) ? "IC1" : "IC2", (i == 0) ? "LVC" : "HC", false, "574");
		apcRegisters[i]->AddSchematicPin("CP", "11");
		pcCircuit->Add(apcRegisters[i]);
	}
	pcFilter = NewMalloc<CRCFilterView>();
	pcFilter->Init(0, 80, ROT_East, "R1", 1000.0f, 1e-9f, RCFD_None);
	pcCircuit->Add(pcFilter);
	AddTestedPin(pcCircuit, apcRegisters[0], "D0", "D", 8, &sTest.pFonts);
	AddTestedPin(pcCircuit, apcRegisters[0], "CP", "CP", 1, &sTest.pFonts);
	AddTestedPin(pcCircuit, apcRegisters[0], "OE", "OE", 1, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("Times"));
	psFile = sTest.pEditor->GetCircuits()->GetOwnFile();
	sTable.Init("Clocks", "Times");
	sTable.AddColumn("D");
	sTable.AddColumn("CP");
	sTable.AddColumn("OE");
	sTable.AddRow("0 0 0");
	sTable.AddRow("0 C 0");
	sTable.AddRow("0 C 0", NanosecondsToTime((int64)6));
	sTest.pEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Together");
	sTable.AddRow("0 0 0");
	sTable.AddRow("FF 1 0");
	sTest.pEditor->SetTest(psFile, &sTable);
	psFile->sSource.szSchematic.Set("Times.kicad_sch");
	aszFiles.Init();
	aszFiles.Add("Output" _FS_ "Times.xml");
	AssertTrue(sTest.pEditor->Save(aszFiles.GetText(0)));

	pFiles = OTMallocHeldByRoot<CCircuitTestFiles>(&aszFiles, &sTest.cFamilies, sTest.pFonts);
	pFiles->RunAll();
	AssertSize(2, pFiles->NumPassed());
	pcFaults = pFiles->GetSignalFaults();
	AssertSize(1, pcFaults->NumFaults());
	psFault = pcFaults->GetFault(0);
	AssertInt(CSF_Pulse, psFault->eFault);
	AssertTrue(psFault->IsTiming());
	AssertString("IC1", psFault->sPin.szPart.Text());
	AssertString("11", psFault->sPin.szPin.Text());
	AssertString("", psFault->sOther.szPart.Text());
	AssertFalse(psFault->bRising);
	AssertDouble(3.3, TimeToNanoseconds(psFault->iNeeded), 1);
	AssertTrue((TimeToNanoseconds(psFault->iLongest) > 0.5) && (TimeToNanoseconds(psFault->iLongest) < 2.5));
	AssertString("Clocks", psFault->szTest.Text());
	AssertSize(2, psFault->uiRow);

	AssertSize(2, pcFaults->NumUnchecked());
	psFault = pcFaults->GetUnchecked(0);
	AssertInt(CSF_NoTimes, psFault->eFault);
	AssertString("IC2", psFault->sPin.szPart.Text());
	AssertString("74HC574", psFault->szPart.Text());
	psFault = pcFaults->GetUnchecked(1);
	AssertInt(CSF_Hold, psFault->eFault);
	AssertString("IC1", psFault->sPin.szPart.Text());
	AssertString("CP", psFault->sOther.szPort.Text());
	AssertSize(8, psFault->aszPins.NumElements());
	AssertString("Together", psFault->szTest.Text());
	AssertSize(4, psFault->uiRow);

	//Nothing clocks the second, and a resistor isn't a chip.
	AssertSize(2, pcFaults->NumChips());
	AssertString("IC1", pcFaults->GetChip(0)->szPart.Text());
	AssertTrue(pcFaults->GetChip(0)->szSchematic.EndsWith("Times.kicad_sch"));
	AssertTrue(pcFaults->GetChip(0)->bSwitched);
	AssertString("IC2", pcFaults->GetChip(1)->szPart.Text());
	AssertFalse(pcFaults->GetChip(1)->bSwitched);

	aszFiles.Kill();
	ORoot()->Remove(pFiles);
	pFiles = NULL;
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A "Panel": a switch of two contacts from G, the first to a debouncer's
// input and the second, closed as it's drawn, to Y, pulled up.  The
// debouncer's output switches a display's common cathode to S, and its
// segments A and C are pins.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* AddPanelCircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*			pcCircuit;
	CContactSwitchView*		pcSwitch;
	CSwitchDebouncerView*	pcDebouncer;
	CPowerSwitchView*		pcPowerSwitch;
	CSegmentDisplayView*	pcDisplay;
	CPullView*				pcPull;

	pcCircuit = pcEditor->AddCircuit("Panel");
	pcSwitch = NewMalloc<CContactSwitchView>();
	pcSwitch->Init(0, 0, ROT_East, "S1", 2, 2);
	pcCircuit->Add(pcSwitch);
	AddTestedPin(pcCircuit, pcSwitch, "1A", "G", 1, pcFonts);
	pcCircuit->AddTrace(-2, 0, -2, 2);
	AddTestedPin(pcCircuit, pcSwitch, "2B", "Y", 1, pcFonts);
	pcPull = NewMalloc<CPullView>();
	pcPull->Init(0, 0, ROT_East, "R1", 10000.0f, PD_Up, 3.3f);
	AddAtTestedPin(pcCircuit, pcPull, pcPull->GetPortView((size)0), "Y");

	pcDebouncer = NewMalloc<CSwitchDebouncerView>();
	pcDebouncer->Init(20, 0, ROT_East, "IC1", "LVC", false, NanosecondsToTime((int64)50000000));
	pcCircuit->Add(pcDebouncer);
	pcCircuit->AddTrace(2, 0, 17, 0);
	AddTestedPin(pcCircuit, pcDebouncer, "OUT", "OUT", 1, pcFonts);

	pcPowerSwitch = NewMalloc<CPowerSwitchView>();
	pcPowerSwitch->Init(40, 0, ROT_East, "IC2");
	pcCircuit->Add(pcPowerSwitch);
	pcCircuit->AddTrace(23, 0, 38, 0);
	AddTestedPin(pcCircuit, pcPowerSwitch, "SOURCE", "S", 1, pcFonts);

	pcDisplay = NewMalloc<CSegmentDisplayView>();
	pcDisplay->Init(60, -9, ROT_East, "DS1", 1, false, false);
	pcCircuit->Add(pcDisplay);
	pcCircuit->AddTrace(42, -1, 60, -1);
	AddTestedPin(pcCircuit, pcDisplay, "A", "SA", 1, pcFonts);
	AddTestedPin(pcCircuit, pcDisplay, "C", "SC", 1, pcFonts);
	AssertTrue(pcEditor->Simulate("Panel"));
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// A column can be a switch, which the test works, or a display, whose lit
// segments it reads.  Let go, a switch is as it's drawn.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestPanel(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	CCircuitTestRun			cRun;
	CCircuitView*			pcCircuit;
	CContactSwitchView*		pcSwitch;
	size					i;

	sTest.Init(true);
	pcCircuit = AddPanelCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertSize(2, GetCircuitTestWidth(pcCircuit, "S1"));
	AssertSize(8, GetCircuitTestWidth(pcCircuit, "DS1"));
	AssertColumnPins(pcCircuit, "S1", "");
	AssertColumnPins(pcCircuit, "IC1", "IC1 isn't a pin of the circuit.");

	sTable.Init("Panel", "Panel");
	sTable.AddColumn("G");
	sTable.AddColumn("S");
	sTable.AddColumn("SA");
	sTable.AddColumn("SC");
	sTable.AddColumn("S1");
	sTable.AddColumn("Y");
	sTable.AddColumn("OUT");
	sTable.AddColumn("DS1");
	sTable.AddRow("0 0 1 1 . L H =05", NanosecondsToTime((int64)100000));
	sTable.AddRow(". . . 0 0 H H =01", NanosecondsToTime((int64)100000));
	sTable.AddRow(". . . . 1 H L =00", NanosecondsToTime((int64)100000));
	sTable.AddRow(". . . . X L H =01", NanosecondsToTime((int64)100000));
	sTable.AddRow(". . . . . . . =03", NanosecondsToTime((int64)100000));
	sTable.AddPart("IC1", "", -1, NanosecondsToTime((int64)1000));
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertString("", cRun.GetError());
	cRun.RunAll();
	for (i = 0; i < 4; i++)
	{
		AssertTestRow(&cRun, i, CTRS_Passed, "");
	}
	AssertTestRow(&cRun, 4, CTRS_Failed, "DS1 is 01 and should be 03");
	cRun.Kill();
	sTable.Kill();

	sTable.Init("Wrong", "Panel");
	sTable.AddColumn("S1");
	sTable.AddColumn("DS1");
	sTable.AddRow("=1 05");
	sTable.AddPart("IC1", "", NanosecondsToTime((int64)1000));
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertFalse(cRun.CanRun());
	AssertString("Part IC1: a switch debouncer needs a debounce time and nothing else.", cRun.GetError());
	cRun.Kill();
	sTable.asParts.Get(0)->iResetTime = -1;
	sTable.asParts.Get(0)->iDebounceTime = 1;
	cRun.Init(&sTable, pcCircuit, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertString("Row 1, S1: a switch is only set.\nRow 1, DS1: a display is only read.", cRun.GetError());
	cRun.Kill();
	sTable.Kill();

	//The contact nearest to a point of the circuit, turned or not.
	pcSwitch = NewMalloc<CContactSwitchView>();
	pcSwitch->Init(10, 10, ROT_East, "S2", 4, 0);
	AssertSize(0, pcSwitch->GetPanelBitAt(SFloat64Vec2(10, 9)));
	AssertSize(2, pcSwitch->GetPanelBitAt(SFloat64Vec2(11, 14.2)));
	pcSwitch->SetRotation(ROT_West);
	AssertSize(2, pcSwitch->GetPanelBitAt(SFloat64Vec2(11, 5.8)));
	SafeKill(pcSwitch);
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Switches, debouncers and displays are saved as they're loaded, and not
// loaded without what they need.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitTestPanelFile(void)
{
	SEditorTest		sTest;
	CCircuitView	cLoaded;
	CXMLWriter		cSavedText;
	CXMLWriter		cLoadedText;
	CFileUtil		cFileUtil;
	SLogConfig		sLogConfig;
	const char*		aszBad[] = { "<Switch name=\"S1\" x=\"0\" y=\"0\" rotation=\"East\" contacts=\"2\" closed=\"4\"/>",
								 "<SwitchDebouncer name=\"IC1\" x=\"0\" y=\"0\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\"/>",
								 "<SegmentDisplay name=\"DS1\" x=\"0\" y=\"0\" rotation=\"East\" digits=\"5\" fourteenSegments=\"false\" commonAnode=\"false\"/>" };
	CTextFile		cText;
	CChars			szText;
	size			i;

	cFileUtil.MakeDir("Output");
	sTest.Init(true);
	cLoaded.Init();
	AssertTrue(SaveCircuitFile(AddPanelCircuit(&sTest.pEditor, &sTest.pFonts), "Output" _FS_ "Panel.xml"));
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Panel.xml"));
	cSavedText.Init();
	SaveCircuitXML(sTest.pEditor->GetCircuits()->Get("Panel"), &cSavedText);
	cLoadedText.Init();
	SaveCircuitXML(&cLoaded, &cLoadedText);
	AssertString(cSavedText.GetText(), cLoadedText.GetText());
	cLoadedText.Kill();
	cSavedText.Kill();
	cLoaded.Kill();
	sTest.Kill();

	sLogConfig = gcLogger.SetSilent();
	for (i = 0; i < sizeof(aszBad) / sizeof(const char*); i++)
	{
		szText.Init("<Logicim version=\"2\"><Circuit>");
		szText.AppendList(aszBad[i], "</Circuit></Logicim>", NULL);
		cText.Init(szText.Text());
		szText.Kill();
		AssertTrue(cText.Write("Output" _FS_ "Panel.xml"));
		cText.Kill();
		cLoaded.Init();
		AssertFalse(LoadCircuitFile(&cLoaded, "Output" _FS_ "Panel.xml"));
		cLoaded.Kill();
	}
	gcLogger.SetConfig(&sLogConfig);
	AssertTrue(cFileUtil.Delete("Output" _FS_ "Panel.xml"));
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
	NumberInit();

	TestCircuitTestPins();
	TestCircuitTestCells();
	TestCircuitTestChanges();
	TestCircuitTestPasses();
	TestCircuitTestFails();
	TestCircuitTestTimes();
	TestCircuitTestErrors();
	TestCircuitTestInside();
	TestCircuitTestParts();
	TestCircuitTestFiles();
	TestCircuitTestColumns();
	TestCircuitTestEditor();
	TestCircuitTestFolder();
	TestCircuitTestLeftToRun();
	TestCircuitTestSignalFaults();
	TestCircuitTestSignalTimes();
	TestCircuitTestPanel();
	TestCircuitTestPanelFile();

	NumberKill();
	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

