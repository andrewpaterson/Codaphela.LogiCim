#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Number.h"
#include "MicroprocessorLib/LongTime.h"
#include "StandardLib/Objects.h"
#include "LogicimLib/CircuitPowerUps.h"
#include "LogicimLib/CircuitTestFiles.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/PortView.h"
#include "LogicimLib/TunnelView.h"
#include "TestLib/Assert.h"
#include "TestEditor.h"


//////////////////////////////////////////////////////////////////////////
//
// A net's tunnel on the port.
//
//////////////////////////////////////////////////////////////////////////
static void JoinPowerUpNet(CCircuitView* pcCircuit, CComponentView* pcPart, const char* szPort, const char* szNet, CCircuitFonts* pcFonts)
{
	CTunnelView*	pcTunnel;
	SInt32Vec2		sPosition;

	AssertNotNull(pcPart->GetPortView(szPort));
	sPosition = pcPart->GetPortView(szPort)->GetGridPosition();
	pcTunnel = NewMalloc<CTunnelView>();
	pcTunnel->Init(sPosition.x, sPosition.y, ROT_East, szNet, false, pcFonts);
	pcCircuit->Add(pcTunnel);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC part with its ports' nets, as "D0 Data,CP CLK".
//
//////////////////////////////////////////////////////////////////////////
//noinspection DataClump: a circuit, a name and the fonts are what every part a test adds needs.
static void AddPowerUpPart(CCircuitView* pcCircuit, const char* szName, const char* szPartType, const char* szNets, CCircuitFonts* pcFonts)
{
	CLogic74PackageView*	pcPart;
	CArrayChars				aszNets;
	CArrayChars				aszNet;
	size					i;

	pcPart = NewMalloc<CLogic74PackageView>();
	pcPart->Init((int32)pcCircuit->NumComponents() * 60, 0, ROT_East, szName, "LVC", false, szPartType);
	pcCircuit->Add(pcPart);
	aszNets.Init();
	aszNets.Split(szNets, ',');
	for (i = 0; i < aszNets.NumElements(); i++)
	{
		aszNet.Init();
		aszNet.Split(aszNets.GetText(i), ' ');
		JoinPowerUpNet(pcCircuit, pcPart, aszNet.GetText(0), aszNet.GetText(1), pcFonts);
		aszNet.Kill();
	}
	aszNets.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AddPowerUpPin(CCircuitView* pcCircuit, const char* szName, const char* szNet, int32 iBitWidth, CCircuitFonts* pcFonts)
{
	CPinView*	pcPin;

	pcPin = NewMalloc<CPinView>();
	pcPin->Init((int32)pcCircuit->NumComponents() * 60, 100, ROT_East, szName, "LVC", false, iBitWidth, RADIX_Hexadecimal, pcFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, 0, false, false);
	pcCircuit->Add(pcPin);
	JoinPowerUpNet(pcCircuit, pcPin, "Port 0", szNet, pcFonts);
}


//////////////////////////////////////////////////////////////////////////
//
// Which row a reset has ended in, 0 for none, of a test with these cells of a
// "~{Reset}" and a "Load Reset".
//
//////////////////////////////////////////////////////////////////////////
static size FindPowerUpResetEnd(CCircuitView* pcCircuit, const char* szRows)
{
	SCircuitTest	sTable;
	CArrayChars		aszRows;
	size			uiRow;
	size			i;
	bool			bFound;

	sTable.Init("Reset", "PowerUps");
	sTable.AddColumn("~{Reset}");
	sTable.AddColumn("Load Reset");
	aszRows.Init();
	aszRows.Split(szRows, ',');
	for (i = 0; i < aszRows.NumElements(); i++)
	{
		sTable.AddRow(aszRows.GetText(i));
	}
	aszRows.Kill();
	bFound = CCircuitPowerUps::FindResetEnd(&sTable, pcCircuit, &uiRow);
	sTable.Kill();
	return bFound ? uiRow + 1 : 0;
}


//////////////////////////////////////////////////////////////////////////
//
// IC1 is a register of data that nothing resets, IC6 one that is reset.  IC2
// is a flip-flop that enables IC4 through a gate, IC7 one that goes to a pin,
// and IC5 one that goes nowhere.  IC8 halves a clock.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* AddPowerUpCircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*	pcCircuit;
	CClockView*		pcClock;

	pcCircuit = pcEditor->AddCircuit("PowerUps");
	AddPowerUpPart(pcCircuit, "IC1", "574", "D0 Data,CP CLK,OE GND,Q0 Q", pcFonts);
	AddPowerUpPart(pcCircuit, "IC2", "1G79", "D Bit,CP CLK,Q Held", pcFonts);
	AddPowerUpPart(pcCircuit, "IC3", "04", "1A Held,1Y Enable", pcFonts);
	AddPowerUpPart(pcCircuit, "IC4", "574", "D0 Data,CP CLK,OE Enable", pcFonts);
	AddPowerUpPart(pcCircuit, "IC5", "1G79", "D Bit,CP CLK", pcFonts);
	AddPowerUpPart(pcCircuit, "IC6", "273", "D0 Data,CP CLK,MR Reset,Q0 R", pcFonts);
	AddPowerUpPart(pcCircuit, "IC7", "1G79", "D Bit,CP CLK,Q F", pcFonts);
	AddPowerUpPart(pcCircuit, "IC8", "1G79", "D Next,CP Run,Q Half", pcFonts);
	AddPowerUpPart(pcCircuit, "IC9", "04", "1A Half,1Y Next", pcFonts);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init((int32)pcCircuit->NumComponents() * 60, 0, ROT_East, "Y1", "LVC", false, 20000000.0, false);
	pcCircuit->Add(pcClock);
	JoinPowerUpNet(pcCircuit, pcClock, "Output", "Run", pcFonts);
	AddPowerUpPin(pcCircuit, "Data", "Data", 8, pcFonts);
	AddPowerUpPin(pcCircuit, "Bit", "Bit", 1, pcFonts);
	AddPowerUpPin(pcCircuit, "CLK", "CLK", 1, pcFonts);
	AddPowerUpPin(pcCircuit, "GND", "GND", 1, pcFonts);
	AddPowerUpPin(pcCircuit, "~{Reset}", "Reset", 1, pcFonts);
	AddPowerUpPin(pcCircuit, "Load Reset", "Load", 1, pcFonts);
	AddPowerUpPin(pcCircuit, "Q", "Q", 8, pcFonts);
	AddPowerUpPin(pcCircuit, "R", "R", 8, pcFonts);
	AddPowerUpPin(pcCircuit, "F", "F", 1, pcFonts);
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// What a reset leaves as it powered up is a fault of a flip-flop, and told of
// apart of data.  What is reset, goes nowhere or runs isn't told of, and
// neither is anything of a test with no reset.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitPowerUpFaults(void)
{
	SEditorTest				sTest;
	SCircuitTest			sTable;
	Ptr<CCircuitTestFiles>	pFiles;
	CCircuitSignalFaults*	pcFaults;
	CFileUtil				cFileUtil;
	CArrayChars				aszFiles;
	SProjectFile*			psFile;
	SCircuitSignalFault*	psFault;
	size					i;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	AddPowerUpCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertTrue(sTest.pEditor->Simulate("PowerUps"));
	psFile = sTest.pEditor->GetCircuits()->GetOwnFile();
	sTable.Init("Resets", "PowerUps");
	sTable.AddColumn("~{Reset}");
	sTable.AddColumn("CLK");
	sTable.AddColumn("GND");
	sTable.AddColumn("Data");
	sTable.AddColumn("Bit");
	sTable.AddRow("0 0 0 0 0", NanosecondsToTime((int64)500));
	sTable.AddRow("1 0 0 0 0", NanosecondsToTime((int64)500));
	sTable.AddRow("1 1 0 0 0", NanosecondsToTime((int64)500));
	sTest.pEditor->SetTest(psFile, &sTable);
	sTable.szName.Set("Clocks");
	sTable.SetCell(0, 0, "1");
	sTest.pEditor->SetTest(psFile, &sTable);
	psFile->sSource.szSchematic.Set("PowerUps.kicad_sch");
	aszFiles.Init();
	aszFiles.Add("Output" _FS_ "PowerUps.xml");
	AssertTrue(sTest.pEditor->Save(aszFiles.GetText(0)));

	for (i = 0; i < 2; i++)
	{
		pFiles = OTMallocHeldByRoot<CCircuitTestFiles>(&aszFiles, &sTest.cFamilies, sTest.pFonts);
		if (i == 1)
		{
			pFiles->CheckPowerUps();
		}
		pFiles->RunAll();
		AssertSize(2, pFiles->NumPassed());
		pcFaults = pFiles->GetSignalFaults();
		AssertSize(i * 2, pcFaults->NumFaults());
		AssertSize(i, pcFaults->NumUnchecked());
		if (i == 1)
		{
			psFault = pcFaults->GetFault(0);
			AssertInt(CSF_NotReset, psFault->eFault);
			AssertString("IC2", psFault->sPin.szPart.Text());
			AssertString("Q", psFault->sPin.szPort.Text());
			AssertString("IC4", psFault->sOther.szPart.Text());
			AssertString("OE", psFault->sOther.szPort.Text());
			AssertString("Resets", psFault->szTest.Text());
			AssertSize(1, psFault->uiRow);
			psFault = pcFaults->GetFault(1);
			AssertInt(CSF_NotReset, psFault->eFault);
			AssertString("IC7", psFault->sPin.szPart.Text());
			AssertString("", psFault->sOther.szPart.Text());
			psFault = pcFaults->GetUnchecked(0);
			AssertInt(CSF_PowerUpData, psFault->eFault);
			AssertString("IC1", psFault->sPin.szPart.Text());
			AssertSize(8, psFault->aszPins.NumElements());
		}
		ORoot()->Remove(pFiles);
		pFiles = NULL;
	}

	aszFiles.Kill();
	sTable.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The reset's end is the row it's let go in, or its pulse's own, the later of
// two resets'.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitPowerUpResetEnd(void)
{
	SEditorTest		sTest;
	CCircuitView*	pcCircuit;

	sTest.Init(true);
	pcCircuit = AddPowerUpCircuit(&sTest.pEditor, &sTest.pFonts);
	AssertSize(2, FindPowerUpResetEnd(pcCircuit, "0 0,1 0,0 0,1 0"));
	AssertSize(3, FindPowerUpResetEnd(pcCircuit, "0 0,. .,1 0"));
	AssertSize(3, FindPowerUpResetEnd(pcCircuit, "0 1,1 1,1 0"));
	AssertSize(2, FindPowerUpResetEnd(pcCircuit, "1 0,C 0,C 0"));
	AssertSize(0, FindPowerUpResetEnd(pcCircuit, "1 0,1 0"));
	AssertSize(0, FindPowerUpResetEnd(pcCircuit, "1 0,0 0"));
	AssertSize(0, FindPowerUpResetEnd(pcCircuit, "0 .,X ."));
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitPowerUps(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();
	NumberInit();

	TestCircuitPowerUpFaults();
	TestCircuitPowerUpResetEnd();

	NumberKill();
	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

