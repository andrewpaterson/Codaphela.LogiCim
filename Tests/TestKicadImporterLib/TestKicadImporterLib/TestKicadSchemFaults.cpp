#include "BaseLib/FileUtil.h"
#include "BaseLib/Number.h"
#include "KicadLib/KicadPathVariables.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/SignalWatch.h"
#include "LogicimLib/CircuitSignalFaults.h"
#include "KicadImporterLib/KicadSchemCheck.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaults.h"
#include "KicadImporterLib/KicadSchemSignalCheck.h"
#include "TestLib/Assert.h"
#include "TestKicadSchemMaker.h"


#define FAULT_FILES	"Output" _FS_ "Faults" _FS_


//The schematics written to Output/Faults, read as the checks read them.
struct SKicadSchemFaultsTest
{
	CKicadPathVariables	cVariables;
	CKicadSchemReads	cReads;
	CKicadSchemFaults	cFaults;
	CFamilyVoltageConfigurationStore	cFamilies;
	CArrayKicadSchemMachine	asMachines;  //That Check doesn't look at.

	void Init(void)
	{
		asMachines.Init();
		cVariables.Init();
		cReads.Init(&cVariables, NULL);
		cFaults.Init();
		cFamilies.Init();
		AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	}

	void Kill(void)
	{
		size	i;

		for (i = 0; i < asMachines.NumElements(); i++)
		{
			asMachines.Get(i)->Kill();
		}
		asMachines.Kill();
		cFamilies.Kill();
		cFaults.Kill();
		cReads.Kill();
		cVariables.Kill();
	}

	//The report of the schematics, "A,B" for A.kicad_sch and B.kicad_sch.
	void Check(const char* szNames, CChars* pszReport)
	{
		CArrayChars	aszNames;
		CArrayChars	aszPaths;
		CArrayChars				aszNotRead;
		CArrayKicadSchemMachine	asNoMachines;
		CChars		szName;
		CChars		szPath;
		size		i;

		szName.Init(szNames);
		aszNames.Init();
		szName.Split(&aszNames, ',');
		szName.Kill();
		aszPaths.Init();
		for (i = 0; i < aszNames.NumElements(); i++)
		{
			szName.Init(FAULT_FILES);
			szName.Append(aszNames.GetText(i));
			szName.Append(".kicad_sch");
			GetFullPath(&szPath, szName.Text());
			aszPaths.Add(szPath.Text());
			szPath.Kill();
			szName.Kill();
		}
		aszNotRead.Init();
		asNoMachines.Init();
		AssertTrue(CheckKicadSchematics(&aszPaths, &asNoMachines, &cReads, &cFamilies, &cFaults, &aszNotRead));
		asNoMachines.Kill();
		aszNotRead.Kill();
		aszPaths.Kill();
		aszNames.Kill();
		pszReport->Init();
		cFaults.GetReport(pszReport);
		pszReport->Replace("\r", "");
	}
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void WriteFaultsSchematic(const char* szName, const char* szParts)
{
	CChars	szFilename;

	szFilename.Init(FAULT_FILES);
	szFilename.Append(szName);
	szFilename.Append(".kicad_sch");
	WriteTestSchematic(szFilename.Text(), szParts);
	szFilename.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The report of the schematics (see SKicadSchemFaultsTest::Check), which are
// those written.  The parts' names are made up, so the list of those with no
// datasheet is left out unless bNoPinouts.
//
//////////////////////////////////////////////////////////////////////////
static void AssertFaults(const char* szExpected, const char* szNames, bool bNoPinouts = false)
{
	SKicadSchemFaultsTest	sTest;
	CChars					szReport;
	const char*				szList;
	CFileUtil				cFileUtil;

	sTest.Init();
	sTest.Check(szNames, &szReport);
	szList = strstr(szReport.Text(), "\n" KICAD_SCHEM_NO_PINOUTS);
	if ((szList != NULL) && !bNoPinouts)
	{
		szReport.Remove(szList - szReport.Text(), szReport.Length());
	}
	AssertString(szExpected, szReport.Text());
	szReport.Kill();
	sTest.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// Nets run through a board's connector to the pins of the symbol it's drawn
// as, whose numbers they are by a Pinout or by one connector, and through a
// sheet by its hierarchical labels and global names.  A net tie's nets are
// one.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemDesignNets(void)
{
	SKicadSchemFaultsTest	sTest;
	CKicadSchemDesign		cDesign;
	SKicadSchemDesignPin*	psPin;
	CChars					szPath;
	CChars					szNets;
	size					i;
	size					j;
	CFileUtil				cFileUtil;

	WriteFaultsSchematic("Child", "J1 Left; pas P 1 A; pas P 2 B\nJ2 Right; pas P 1 C; pas P 2 X\nR1 1k; pas ~ 1 A; pas ~ 2 X\nR2 1k; pas ~ 1 B; pas ~ 2 C\n");
	WriteFaultsSchematic("Sheet", "R3 1k; pas ~ 1 >IN; pas ~ 2 !RESET\nR4 1k; pas ~ 1 LOCAL; pas ~ 2 -\n");
	WriteFaultsSchematic("Top", "B1 Child Schematic=Child.kicad_sch Pinout=J1+1-2,J2+2-1; pas A 1 ONE; pas B 2 TWO; pas X 3 THREE; pas C 4 FOUR\n"
		"R5 1k; pas ~ 1 ONE; pas ~ 2 THREE\nR6 1k; pas ~ 1 TWO; pas ~ 2 LOCAL\nSHEET Left Sheet.kicad_sch; pas IN FOUR\nR7 1k; pas ~ 1 !RESET; pas ~ 2 OTHER\nNT1 Tie; pas ~ 1 OTHER; pas ~ 2 LOCAL\n");
	sTest.Init();
	cDesign.Init(&sTest.cReads);
	GetFullPath(&szPath, FAULT_FILES "Top.kicad_sch");
	AssertTrue(cDesign.Build(szPath.Text()));
	szPath.Kill();
	AssertSize(3, cDesign.NumPlaces());
	AssertString("", cDesign.GetPlace(0)->szPath.Text());
	AssertString("B1", cDesign.GetPlace(1)->szPath.Text());
	AssertFalse(cDesign.GetPlace(1)->IsSheet());
	AssertString("Left", cDesign.GetPlace(2)->szPath.Text());
	AssertTrue(cDesign.GetPlace(2)->IsSheet());

	szNets.Init();
	for (i = 0; i < cDesign.NumNets(); i++)
	{
		for (j = 0; j < cDesign.GetNet(i)->uiNumPins; j++)
		{
			psPin = cDesign.GetNetPin(i, j);
			AssertSize(i, psPin->uiNet);
			szNets.Append((j == 0) ? "" : " ");
			szNets.Append(psPin->pcSymbol->GetReference());
			szNets.Append('.');
			szNets.Append(psPin->pcPin->GetNumber());
		}
		szNets.Append((cDesign.GetNet(i)->uiNumPins > 0) ? "\n" : "");
	}
	AssertString("R5.1 R1.1\nR6.1 R2.1\nR5.2 R1.2\nR2.2 R3.1\nR6.2 NT1.2 R7.2 NT1.1\nR7.1 R3.2\nR4.1\nR4.2\n", szNets.Text());
	szNets.Kill();
	cDesign.Kill();
	sTest.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// A chip's supply comes from a connector, a regulator or a transistor,
// through a bead or a power switch.  One that comes from none is a fault, told once for the
// chip's rail.  A supply pin may be on a ground, or a ground pin on a supply,
// and two supplies or two regulators' outputs may be joined.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSupplies(void)
{
	WriteFaultsSchematic("Good", "J1 In; pas P 1 5V; pas P 2 GND\nIC1 Reg; pas 3.3VOut 1 3.3V; pas 6VIn 2 5V; pas GND 3 GND; pas 3.3VOut 4 3.3V\nFB1 Bead; pas ~ 1 3.3V; pas ~ 2 VA\n"
		"IC2 Gate; pas 3V 5 VA; pas GND 3 GND\nQ1 Fet; pas S 1 5V; pas D 2 SW\nIC3 Gate; pas VCC 5 SW; pas GND 3 GND; nc VCC 6 -; out OUT 7 Y\nIC4 Osc; pas VCC 5 5V; pas GND 3 GND; out OUT 7 Z\n"
		"S1 Power; pas ~ 1 5V; pas ~ 2 ON\nIC5 Gate; pas VCC 5 ON; pas GND 3 GND\n");
	AssertFaults("Boards checked: 1\nFaults: 0\n", "Good");

	WriteFaultsSchematic("Bad", "J1 In; pas P 1 5V; pas P 2 GND\nIC10 Gate; pas 3V 5 -; pas GND 3 -; in A 1 5V\nIC2 Gate; pas VCC(A) 1 RAIL; pas VCC(B) 2 RAIL; pas GND 3 5V\nIC3 Gate; pas 3V 1 GND; pas GND 2 GND\n"
		"IC4 Reg; pas 3.3VOut 1 3.3V; pas 6VIn 2 5V; pas GND 3 GND\nIC5 Reg; pas 3.3VOut 1 3.3V; pas 6VIn 2 5V; pas GND 3 GND\nR1 1k; pas ~ 1 5V; pas ~ 2 RAIL\n");
	AssertFaults("Boards checked: 1\nFaults: 6\n\nBad\n"
		"  No supply, IC2 pin 1: nothing supplies its VCC(A), nor 1 more pins on the same rail\n"
		"  Wrong supply, IC2 pin 3: its GND is on a supply\n"
		"  Wrong supply, IC3 pin 1: its 3V is on a ground\n"
		"  Two sources, IC4 pin 1: two regulators' outputs are joined on its 3.3VOut\n"
		"  No supply, IC10 pin 3: nothing supplies its GND\n"
		"  No supply, IC10 pin 5: nothing supplies its 3V\n", "Bad");
}


//////////////////////////////////////////////////////////////////////////
//
// A board is checked where it's drawn, not alone.  Its own fault is told
// once, one that comes of what it's joined to with where that is.  Supplies
// of two voltages can be joined through it.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemFaultPlaces(void)
{
	WriteFaultsSchematic("Child", "J1 Edge; pas P 1 3.3V; pas P 2 GND; pas P 3 X\nIC1 Gate; pas 3V 5 3.3V; pas GND 3 GND\nIC2 Gate; pas 3V 5 -; pas GND 3 GND\n");
	WriteFaultsSchematic("Middle", "J1 Edge; pas P 1 3.3V; pas P 2 GND\nB1 Child Schematic=Child.kicad_sch; pas 3.3V 1 -; pas GND 2 GND; pas X 3 -\nB2 Child Schematic=Child.kicad_sch; pas 3.3V 1 3.3V; pas GND 2 GND; pas X 3 -\n");
	WriteFaultsSchematic("Top", "J1 Edge; pas P 1 5V; pas P 2 GND\nB7 Middle Schematic=Middle.kicad_sch; pas 3.3V 1 5V; pas GND 2 GND\n");
	AssertFaults("Boards checked: 1\nFaults: 3\n\nChild\n"
		"  No supply, IC1 pin 5: nothing supplies its 3V (on Top B7/B1)\n"
		"  Supplies joined, IC1 pin 5: supplies of 5V and 3.3V are joined on its 3V (on Top B7/B2)\n"
		"  No supply, IC2 pin 5: nothing supplies its 3V\n", "Child,Middle,Top");
}


//////////////////////////////////////////////////////////////////////////
//
// A pin that all the units of a symbol have is one pin, and the design's pins
// are its nets' with nothing between them.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemDesignRepeatedPins(void)
{
	SKicadSchemFaultsTest	sTest;
	CKicadSchemDesign		cDesign;
	CChars					szPath;
	size					uiNumPins;
	size					i;
	CFileUtil				cFileUtil;

	WriteFaultsSchematic("Units", "IC1 Gates; pas VCC 5 5V; pas VCC 5 5V; pas VCC 5 5V; pas GND 2 GND; pas GND 2 GND; in A 1 X; out Y 3 Z\nR1 1k; pas ~ 1 X; pas ~ 2 5V\n");
	GetFullPath(&szPath, FAULT_FILES "Units.kicad_sch");
	sTest.Init();
	cDesign.Init(&sTest.cReads);
	AssertTrue(cDesign.Build(szPath.Text()));
	uiNumPins = 0;
	for (i = 0; i < cDesign.NumNets(); i++)
	{
		AssertSize(uiNumPins, cDesign.GetNet(i)->uiFirstPin);
		uiNumPins += cDesign.GetNet(i)->uiNumPins;
	}
	AssertSize(6, uiNumPins);
	AssertSize(6, cDesign.NumPins());
	cDesign.Kill();
	sTest.Kill();
	szPath.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// An input is driven through a resistor, a switch or a transceiver that may
// be turned to it, and pulled by one of a network.  A connector may drive it.
// An enable or a DIR on a supply, itself or by a resistor, makes a pin what
// it then is.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemInputs(void)
{
	//Everything's driven: IC1 by R1 from IC2, IC3 through S1 from J1, IC4 by RN1, IC5 by either side of IC6, IC7 by IC6's A.
	WriteFaultsSchematic("Good", "J1 In; pas P 1 5V; pas P 2 GND; pas P 3 X; pas P 4 DIR; pas P 5 ~{EN}\n"
		"IC1 Gate; in A 1 N1; out Y 2 X\nIC2 Gate; in A 1 X; out Y 2 N2\nR1 1k; pas ~ 1 N1; pas ~ 2 N2\nIC3 Gate; in A 1 N3; out Y 2 -\nS1 Sw; pas ~ 1 N3; pas ~ 2 X\n"
		"RN1 CAY16-103J4LF; pas R1 1 N4; pas R1 8 5V; pas R2 2 N5; pas R2 7 GND\nIC4 Gate; in A 1 N4; in B 2 N5; out Y 3 -\n"
		"IC6 74LVC245; in DIR 1 DIR; in ~{OE} 19 ~{EN}; tri A0 2 N7; tri B0 18 N6\nIC5 Gate; in A 1 N6; out Y 2 -\nIC7 Gate; in A 1 N7; out Y 2 -\n");
	AssertFaults("Boards checked: 1\nFaults: 0\n", "Good");

	//IC2's outputs are off, IC3's DIR makes its A0 an input and IC4's its B0, by a resistor; IC6 is a gate whose symbol has passive pins.
	WriteFaultsSchematic("Bad", "J1 In; pas P 1 5V; pas P 2 GND; pas P 3 X\nIC1 Gate; in A 1 N1; in B 2 N1; out Y 3 -\nR1 1k; pas ~ 1 N1; pas ~ 2 N2\nC1 1uF; pas ~ 1 N1; pas ~ 2 X\n"
		"IC2 74LVC244; in ~{1OE} 1 5V; in ~{2OE} 19 X; in 1A0 2 X; tri 1Y0 18 N3; in 2A0 11 X; tri 2Y0 9 N4\nIC5 Gate; in A 1 N3; in B 2 N4; out Y 3 -\n"
		"IC3 74LVC245; in DIR 1 5V; in ~{OE} 19 GND; tri A0 2 N5; tri B0 18 N6\nIC4 74ALVC164245; in 1DIR 1 N7; in 1~{OE} 48 GND; bi 1A0 47 N8; bi 1B0 2 N9\nR2 10k; pas ~ 1 N7; pas ~ 2 GND\n"
		"IC6 74LVC32; pas 1A 1 N10; pas 1B 2 X; pas 1Y 3 -\n");
	AssertFaults("Boards checked: 1\nFaults: 5\n\nBad\n"
		"  Not driven, IC1 pin 1: nothing drives or pulls its A, nor 1 more pins on the same net\n"
		"  Not driven, IC3 pin 2: nothing drives or pulls its A0\n"
		"  Not driven, IC4 pin 2: nothing drives or pulls its 1B0\n"
		"  Not driven, IC5 pin 1: nothing drives or pulls its A\n"
		"  Not driven, IC6 pin 1: nothing drives or pulls its 1A\n", "Bad");
}


//////////////////////////////////////////////////////////////////////////
//
// Two outputs that are always on can't be joined, nor one put on a supply,
// but for the unused half of a buffer that makes the same level.  Those that
// can be turned off can be: a memory's, a processor's with a BE, a bus
// switch's.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemOutputs(void)
{
	WriteFaultsSchematic("Good", "J1 In; pas P 1 5V; pas P 2 GND; pas P 3 X; pas P 4 BE; pas P 5 ~{WE}\nIC1 74LVC244; in ~{1OE} 1 X; in 1A0 2 X; tri 1Y0 18 D\n"
		"IC2 74LVC244; in ~{1OE} 1 GND; in 1A0 2 X; tri 1Y0 18 D\nIC3 Ram; in ~{CE} 1 GND; in ~{OE} 2 GND; in ~{WE} 3 ~{WE}; tri D0 4 D\n"
		"IC4 Mpu; in BE 1 BE; out A0 2 A\nIC5 Gate; in A 1 X; out Y 2 A\nIC6 CBT3257; in ~{OE} 1 GND; tri 1A 2 D; tri 1B1 3 A\n"
		"IC7 74LVC244; in ~{1OE} 1 GND; in 1A0 2 GND; tri 1Y0 18 GND\n");
	AssertFaults("Boards checked: 1\nFaults: 0\n", "Good");

	WriteFaultsSchematic("Child", "J1 Edge; pas P 1 A; pas P 2 GND\nIC9 Gate; in A 1 GND; out Y 2 A\n");
	WriteFaultsSchematic("Bad", "J1 In; pas P 1 5V; pas P 2 GND; pas P 3 X\nIC1 Gate; in A 1 X; out Y 2 D\nIC2 74LVC244; in ~{1OE} 1 GND; in 1A0 2 X; tri 1Y0 18 D\n"
		"IC3 Rom; in ~{CE} 1 GND; in ~{OE} 2 GND; in ~{WE} 3 5V; tri D0 4 D\nIC4 Gate; in A 1 X; out Y 2 GND\nIC5 74LVC244; in ~{1OE} 1 GND; in 1A0 2 5V; tri 1Y0 18 GND\n"
		"IC6 Mpu; in BE 1 5V; out A0 2 A\nB1 Child Schematic=Child.kicad_sch; pas A 1 A; pas GND 2 GND\n");
	AssertFaults("Boards checked: 1\nFaults: 5\n\nBad\n"
		"  Outputs joined, IC2 pin 18: its 1Y0 is joined to IC1 pin 2, and both are always on\n"
		"  Outputs joined, IC3 pin 4: its D0 is joined to IC1 pin 2, and both are always on\n"
		"  Output on a supply, IC4 pin 2: its Y is on a ground\n"
		"  Output on a supply, IC5 pin 18: its 1Y0 is on a ground\n\n"
		"Child\n"
		"  Outputs joined, IC9 pin 2: its Y is joined to IC6 pin 2 of Bad, and both are always on\n", "Child,Bad");
}


//////////////////////////////////////////////////////////////////////////
//
// Boards plugged together: a pin of each connector is joined to the other's
// of its number, so what nothing drives there is a fault, and an output on
// each a clash.  The pins of a connector with nothing in it may be driven.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemMachineNets(void)
{
	SKicadSchemMachine		sMachine;
	SKicadSchemFaultsTest	sTest;
	CKicadSchemDesign		cDesign;
	CKicadSchemFaults		cFaults;
	CChars					szPath1;
	CChars					szPath2;
	CChars					szReport;
	CFileUtil				cFileUtil;

	WriteFaultsSchematic("Card", "J1 Edge; pas P 1 5V; pas P 2 GND; pas P 3 Q; pas P 4 N; pas P 5 CLK\nJ2 Spare; pas P 1 Free\nIC1 Gate; in A 1 Q; in B 2 N; out Y 3 CLK\nIC2 Gate; in A 1 Free; out Y 2 -\n");
	WriteFaultsSchematic("Main", "J9 Power; pas P 1 5V; pas P 2 GND\nSLOT1 Edge; pas P 1 5V; pas P 2 GND; pas P 3 D; pas P 5 CLK\nIC5 Gate; in A 1 CLK; out Y 2 D\nIC6 Gate; in A 1 D; out Y 2 CLK\n");
	GetFullPath(&szPath1, FAULT_FILES "Card.kicad_sch");
	GetFullPath(&szPath2, FAULT_FILES "Main.kicad_sch");
	sMachine.Init("/A/LogiCim/Machines/Both.xml");
	sMachine.AddBoard("Card 1", szPath1.Text());
	sMachine.AddBoard("Main", szPath2.Text());
	sMachine.AddPlug("Card 1", "J1", "Main", "SLOT1");
	sMachine.AddPlug("Card 1", "J2", "Gone", "J1");

	sTest.Init();
	cDesign.Init(&sTest.cReads);
	AssertTrue(cDesign.Build(&sMachine));
	AssertSize(3, cDesign.NumPlaces());
	AssertString("Card 1", cDesign.GetPlace(1)->szPath.Text());
	AssertFalse(cDesign.GetPlace(1)->IsSheet());
	cFaults.Init();
	CheckKicadSchemDesign(&cDesign, &sTest.cFamilies, &cFaults);
	cFaults.Sort();
	szReport.Init();
	cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 1\nFaults: 2\n\nCard\n  Not driven, IC1 pin 2: nothing drives or pulls its B\n\nMain\n  Outputs joined, IC6 pin 2: its Y is joined to IC1 pin 3 of Card, and both are always on\n\n" KICAD_SCHEM_NO_PINOUTS ": 3\n    Gate\n    Power\n    Spare\n", szReport.Text());
	szReport.Kill();
	cFaults.Kill();
	cDesign.Kill();
	sTest.Kill();
	sMachine.Kill();
	szPath2.Kill();
	szPath1.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// A signal that a board has on another pin than its symbol, or than the net
// named after it, is a fault, and so is one it needs on a pin the symbol calls
// N.C.  Other names for the same thing, a signal it only gives, and one name
// with more to it aren't.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSignals(void)
{
	const char*	szChild;

	szChild = "J1 Edge; pas P 1 ~{ReadLow}; pas P 2 Ready; pas P 3 ~{Reset}; pas P 4 CLK; pas P 5 Spare; pas P 6 ~{Reset}_{5V}\n"
		"IC1 Gate; in A 1 ~{ReadLow}; in B 2 CLK; in C 3 ~{Reset}; out Y 4 Ready\nIC2 Gate; in A 1 CLK; out Y 2 Spare\nIC3 Gate; in A 1 CLK; out Y 2 ~{Reset}_{5V}\n";
	WriteFaultsSchematic("Child", szChild);
	WriteFaultsSchematic("Good", "J1 In; pas P 1 RL; pas P 2 K; pas P 3 R3\n"
		"B1 Child Schematic=Child.kicad_sch; pas ~{Read_Low} 1 RL; pas RDY 2 Q; pas ~{Reset} 3 R3; pas CLOCK 4 K; pas N.C. 5 -; pas ~{Reset}_{5V} 6 ~{Reset}\nIC1 Gate; in A 1 Q; in B 2 ~{Reset}; out Y 3 -\n");
	AssertFaults("Boards checked: 1\nFaults: 0\n", "Child,Good");

	WriteFaultsSchematic("Child", szChild);
	WriteFaultsSchematic("Symbol", "J1 In; pas P 1 RL; pas P 2 K; pas P 3 R3\n"
		"B1 Child Schematic=Child.kicad_sch; pas Ready 1 RL; pas ~{Read_Low} 2 Q; pas ~{Reset} 3 R3; pas N.C. 4 -; pas N.C. 5 -; pas ~{Reset}_{5V} 6 -\nIC1 Gate; in A 1 Q; out Y 2 -\n");
	WriteFaultsSchematic("Nets", "J1 In; pas P 1 Ready; pas P 2 K; pas P 3 R3\n"
		"B1 Child Schematic=Child.kicad_sch; pas L 1 Ready; pas R 2 Q; pas ~{Reset} 3 R3; pas CLK 4 K; pas N.C. 5 -; pas ~{Reset}_{5V} 6 -\nIC1 Gate; in A 1 Q; out Y 2 -\n");
	AssertFaults("Boards checked: 2\nFaults: 4\n\n"
		"Child\n  Not driven, IC1 pin 2: nothing drives or pulls its B, nor 2 more pins on the same net (on Symbol B1)\n\n"
		"Nets\n  Signal on another pin, B1 pin 2: the other board has its Ready here, and the net of that name is on pin 1\n\n"
		"Symbol\n  Signal on another pin, B1 pin 1: the other board has its ~{ReadLow} here, which the symbol has on pin 2, one of 2 that are on other pins\n"
		"  Signal left open, B1 pin 4: the board needs CLK here, and the symbol calls the pin N.C.\n", "Child,Nets,Symbol");
}


//////////////////////////////////////////////////////////////////////////
//
// A board's grounds are all joined where it's used.  If none is, that is no
// supply.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemGrounds(void)
{
	const char*	szChild;

	szChild = "J1 Edge; pas P 1 GND; pas P 2 5V; pas P 3 GND; pas P 4 GND\nIC1 Gate; pin VCC 5 5V; pin GND 3 GND\n";
	WriteFaultsSchematic("Child", szChild);
	WriteFaultsSchematic("Good", "J1 In; pas P 1 GND; pas P 2 5V\nB1 Child Schematic=Child.kicad_sch; pas GND 1 GND; pas 5V 2 5V; pas GND 3 GND; pas GND 4 GND\n");
	WriteFaultsSchematic("Open", "J1 In; pas P 1 GND; pas P 2 5V\nB1 Child Schematic=Child.kicad_sch; pas GND 1 GND; pas 5V 2 5V; pas GND 3 -; pas GND 4 -\n");
	WriteFaultsSchematic("None", "J1 In; pas P 1 GND; pas P 2 5V\nB1 Child Schematic=Child.kicad_sch; pas GND 1 -; pas 5V 2 5V; pas GND 3 -; pas GND 4 -\n");
	AssertFaults("Boards checked: 3\nFaults: 2\n\n"
		"Child\n  No supply, IC1 pin 3: nothing supplies its GND (on None B1)\n\n"
		"Open\n  Ground left open, B1 pin 3: the other board has a ground here, and nothing is joined to it, 2 of its 3 ground pins\n", "Child,Good,Open,None");
}


//////////////////////////////////////////////////////////////////////////
//
// A bus that is turned round and back again is right, and one that comes back
// as another in the opposite order, or with bits exchanged, isn't: through
// buffers, latches, multiplexers and resistors, but not an adder.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemBuses(void)
{
	const char*	szBuffer;

	szBuffer = "J1 Edge; pas P 1 D0_{IN}; pas P 2 D1_{IN}; pas P 3 D2_{IN}; pas P 4 D3_{IN}; pas P 5 D0; pas P 6 D1; pas P 7 D2; pas P 8 D3; pas P 9 5V; pas P 10 GND\n"
		"IC1 74LVC245; in DIR 1 5V; in ~{OE} 19 GND; tri A0 2 D3_{IN}; tri A1 3 D2_{IN}; tri A2 4 D1_{IN}; tri A3 5 D0_{IN}; tri B0 6 D3; tri B1 7 D2; tri B2 8 D1; tri B3 9 D0\n";
	WriteFaultsSchematic("Buffer", szBuffer);
	WriteFaultsSchematic("Good", "J1 In; pas P 1 DD0; pas P 2 DD1; pas P 3 DD2; pas P 4 DD3; pas P 5 5V; pas P 6 GND\nJ2 Out; pas P 1 D0; pas P 2 D1; pas P 3 D2; pas P 4 D3\n"
		"B1 Buffer Schematic=Buffer.kicad_sch; pas D0_{IN} 1 DD3; pas D1_{IN} 2 DD2; pas D2_{IN} 3 DD1; pas D3_{IN} 4 DD0; pas D0 5 D3; pas D1 6 D2; pas D2 7 D1; pas D3 8 D0; pas 5V 9 5V; pas GND 10 GND\n");
	WriteFaultsSchematic("Turned", "J1 In; pas P 1 DD0; pas P 2 DD1; pas P 3 DD2; pas P 4 DD3; pas P 5 5V; pas P 6 GND\nJ2 Out; pas P 1 D0_{5V}; pas P 2 D1_{5V}; pas P 3 D2_{5V}; pas P 4 D3_{5V}\n"
		"B1 Buffer Schematic=Buffer.kicad_sch; pas D0_{IN} 1 DD0; pas D1_{IN} 2 DD1; pas D2_{IN} 3 DD2; pas D3_{IN} 4 DD3; pas D0 5 D3_{5V}; pas D1 6 D2_{5V}; pas D2 7 D1_{5V}; pas D3 8 D0_{5V}; pas 5V 9 5V; pas GND 10 GND\n");
	AssertFaults("Boards checked: 2\nFaults: 1\n\nTurned\n  Bits out of order, B1 pin 1: DD0 comes back as D3_{5V}, one of 4 bits of the bus that are out of order\n", "Buffer,Good,Turned");

	//It's told at the same pin on another board, though that has the other bus's name first.
	WriteFaultsSchematic("Buffer", szBuffer);
	WriteFaultsSchematic("Turned", "J1 In; pas P 1 DD0; pas P 2 DD1; pas P 3 DD2; pas P 4 DD3; pas P 5 5V; pas P 6 GND; pas P 7 D0_{5V}; pas P 8 D1_{5V}; pas P 9 D2_{5V}; pas P 10 D3_{5V}\n"
		"B1 Buffer Schematic=Buffer.kicad_sch; pas D0_{IN} 1 DD0; pas D1_{IN} 2 DD1; pas D2_{IN} 3 DD2; pas D3_{IN} 4 DD3; pas D0 5 D3_{5V}; pas D1 6 D2_{5V}; pas D2 7 D1_{5V}; pas D3 8 D0_{5V}; pas 5V 9 5V; pas GND 10 GND\n");
	WriteFaultsSchematic("Host", "J1 In; pas P 1 D0_{5V}; pas P 2 D1_{5V}; pas P 3 D2_{5V}; pas P 4 D3_{5V}; pas P 5 5V; pas P 6 GND; pas P 7 DD0; pas P 8 DD1; pas P 9 DD2; pas P 10 DD3\n"
		"B2 Turned Schematic=Turned.kicad_sch; pas A0 1 DD0; pas A1 2 DD1; pas A2 3 DD2; pas A3 4 DD3; pas 5V 5 5V; pas GND 6 GND; pas B0 7 K3; pas B1 8 K2; pas B2 9 K1; pas B3 10 K0\n");
	AssertFaults("Boards checked: 1\nFaults: 1\n\nTurned\n  Bits out of order, B1 pin 1: DD0 comes back as D3_{5V}, one of 4 bits of the bus that are out of order\n", "Buffer,Turned,Host");

	//Q is turned round by IC1 and back by IC2, and IC3 is an adder.
	WriteFaultsSchematic("Good", "J1 In; pas P 1 D0; pas P 2 D1; pas P 3 D2; pas P 4 5V; pas P 5 GND; pas P 6 CP; pas P 7 S0; pas P 8 S1; pas P 9 S2\nJ2 Out; pas P 1 OP0; pas P 2 OP1; pas P 3 OP2\n"
		"IC1 74LVC574; in CP 1 CP; in ~{OE} 2 GND; in D0 3 D2; in D1 4 D1; in D2 5 D0; tri Q0 6 Q0; tri Q1 7 Q1; tri Q2 8 Q2\n"
		"IC2 74LVC574; in CP 1 CP; in ~{OE} 2 GND; in D0 3 Q0; in D1 4 Q1; in D2 5 Q2; tri Q0 6 OP2; tri Q1 7 OP1; tri Q2 8 OP0\n"
		"IC3 74HC283; in A0 1 D0; in A1 2 D1; in A2 3 D2; in B0 4 S2; in B1 5 S1; in B2 6 S0\n");
	WriteFaultsSchematic("Mux", "J1 In; pas P 1 A3; pas P 2 A4; pas P 3 A5; pas P 4 V3; pas P 5 V4; pas P 6 V5; pas P 7 S; pas P 8 GND; pas P 9 A2; pas P 10 V2\nJ2 Out; pas P 1 M0; pas P 2 M1; pas P 3 M2; pas P 4 M3\n"
		"IC1 74LVC257; in S 1 S; in ~{OE} 2 GND; in 1I0 3 A2; in 1I1 4 V2; tri 1Y 5 M0; in 2I0 6 A3; in 2I1 7 V4; tri 2Y 8 M1; in 3I0 9 A4; in 3I1 10 V3; tri 3Y 11 M2; in 4I0 12 A5; in 4I1 13 V5; tri 4Y 14 M3\n");
	AssertFaults("Boards checked: 2\nFaults: 2\n\nMux\n"
		"  Bits out of order, IC1 pin 6: A3 comes back as V4, one of 2 bits of the bus that are out of order\n"
		"  Bits out of order, IC1 pin 10: V3 comes back as M2, one of 2 bits of the bus that are out of order\n", "Good,Mux");
}


//////////////////////////////////////////////////////////////////////////
//
// A bus turned round on its way to a board that has another the right way
// round is out of order, but not if all the board's are turned.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemBusTurnedAlone(void)
{
	WriteFaultsSchematic("Control", "J1 Edge; pas P 1 H0; pas P 2 H1; pas P 3 H2; pas P 4 A0; pas P 5 A1; pas P 6 A2\nIC1 Rom; in A0 1 A0; in A1 2 A1; in A2 3 A2; tri D0 4 H0; tri D1 5 H1; tri D2 6 H2\n");
	WriteFaultsSchematic("Alone", "J1 In; pas P 1 HD0; pas P 2 HD1; pas P 3 HD2; pas P 4 A0; pas P 5 A1; pas P 6 A2\n"
		"B1 Control Schematic=Control.kicad_sch; pas H0 1 HD2; pas H1 2 HD1; pas H2 3 HD0; pas A0 4 A0; pas A1 5 A1; pas A2 6 A2\n");
	WriteFaultsSchematic("All", "J1 In; pas P 1 HD0; pas P 2 HD1; pas P 3 HD2; pas P 4 A0; pas P 5 A1; pas P 6 A2\n"
		"B1 Control Schematic=Control.kicad_sch; pas H0 1 HD2; pas H1 2 HD1; pas H2 3 HD0; pas A0 4 A2; pas A1 5 A1; pas A2 6 A0\n");
	AssertFaults("Boards checked: 2\nFaults: 1\n\nAlone\n  Bits out of order, B1 pin 3: HD0 is the other board's H2, one of 2 bits of the bus that are out of order\n", "Control,Alone,All");
}


//////////////////////////////////////////////////////////////////////////
//
// A symbol's pins are its datasheet's, whichever of the datasheet's names or
// supplies it has, and it's told of once however many of the part there are.
// A part with no datasheet is listed, but not a connector whose pins aren't
// named.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemPinouts(void)
{
	WriteFaultsSchematic("Good", "J1 In; pas 1 1 A; pas 2 2 B; pas VIN 3 5V; pas X 4 GND; pas Y 5 3V\n"
		"IC1 74LVC2G08DP; in 1A 1 A; in 1B 2 B; out 2Y 3 -; pin GND 4 GND; in 2A 5 A; in 2B 6 B; out 1Y 7 -; pin 3V 8 3V\n"
		"IC2 LD1117S33CTR; pin GND 1 GND; out 3.3VOut 2 3V; pin 15VIn 3 5V; out 3.3VOut 4 3V\n"
		"IC3 74LVC2G74DP; in CP 1 A; in D 2 B; out ~{Q} 3 -; pin GND 4 GND; out Q 5 -; in ~{RD} 6 B; in ~{SD} 7 B; pin VCC 8 3V\n"
		"IC4 74LVC2T45; pin 3V 1 3V; pas A0 2 A; pin GND 4 GND; pin 5V 8 5V\nIC5 SN74LVC2T45DCTR; pin 3V 1 3V; pas A0 2 A; in DIR 5 A; pas B0 7 B; pin GND 4 GND; pin 5V 8 5V\n"
		"J2 618015330923; pas RED 1 A; pas GREEN 2 B; pas GND 5 GND\n");
	WriteFaultsSchematic("Wrong", "J1 74LVC00; pas 1 1 A; pas 2 2 B; pas 3 3 GND; pas 4 4 3V\n"
		"IC1 74LVC02APW,118; in 1A 1 A; in 1B 2 B; out 1Y 3 -; pin GND 7 GND; pin 3V 14 3V\nIC2 74LVC02APW,118; in 1A 1 A; in 1B 2 B; out 1Y 3 -; pin GND 7 GND; pin 3V 14 3V\n"
		"IC3 74LVC2G74DP; in CP 1 A; in D 2 B; out Q 3 -; pin GND 4 GND; out ~{Q} 5 -; in ~{RD} 6 B; in ~{SD} 7 B; pin VCC 8 3V\n");
	AssertFaults("Boards checked: 2\nFaults: 2\n\nWrong\n"
		"  Wrong pinout, IC1 pin 1: its symbol calls the pin 1A, and the 74LVC02A's datasheet 1Y, one of 3 pins that differ\n"
		"  Wrong pinout, IC3 pin 3: its symbol calls the pin Q, and the 74LVC2G74's datasheet ~Q, one of 2 pins that differ\n\n"
		"Parts whose pins weren't checked, as they have no datasheet: 2\n    74LVC2T45\n    In\n", "Good,Wrong", true);
}


//////////////////////////////////////////////////////////////////////////
//
// Highs between parts of different supplies.  An ABT's high is about 3.6V at
// most, whatever its supply; a small resistor passes a high on, and a bus
// switch no more than 4V of one.  A pull-up doesn't raise an output's high, and
// one on a connector's net may be only half of its termination.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemLevels(void)
{
	WriteFaultsSchematic("Good", "J1 In; pas 1 1 A; pas 2 2 5V; pas 3 3 GND; pas 4 4 3.3V; pas 5 5 1.6V; pas 6 6 T\n"
		"IC1 74LVC1G04GV,125; in A 2 A; pin GND 3 GND; out Y 4 N; pin 3V 5 3.3V\n"
		"IC2 SN74AHCT132PWR; in 1A 1 N; in 1B 2 T; out 1Y 3 M; pin GND 7 GND; pin 5V 14 5V\n"
		"IC3 74LVC1G04GV,125; in A 2 P; pin GND 3 GND; out Y 4 -; pin 3V 5 3.3V\n"
		"IC4 SN74ABT245BDBR; in DIR 1 5V; tri A0 2 N; pin GND 10 GND; tri B0 18 Q; in ~{OE} 19 GND; pin 5V 20 5V\n"
		"IC5 SST39VF010-70-4I-NHE; in A0 12 Q; tri DQ0 13 N2; pin GND 16 GND; in ~{CE} 22 C; pin 3V 32 3.3V\n"
		"R1 20; pas ~ 1 M; pas ~ 2 P\nR2 10k; pas ~ 1 C; pas ~ 2 3.3V\nR3 100; pas ~ 1 T; pas ~ 2 1.6V\n");
	WriteFaultsSchematic("Bad", "J1 In; pas 1 1 A; pas 2 2 5V; pas 3 3 GND; pas 4 4 3.3V\n"
		"IC1 74LVC1G04GV,125; in A 2 A; pin GND 3 GND; out Y 4 N; pin 3V 5 3.3V\n"
		"IC2 74LVC1G04GV,125; in A 2 N; pin GND 3 GND; out Y 4 -; pin 3V 5 5V\n"
		"IC3 MAX9010EXT+T; pas OUT 1 -; pas GND 2 GND; pas IN+ 3 A; pas IN- 4 A; pas VCC 5 3.3V; pas VCC 6 3.3V\n"
		"IC4 SN74AHCT132PWR; in 1A 1 A; in 1B 2 A; out 1Y 3 M; pin GND 7 GND; pin 5V 14 5V\n"
		"IC5 SST39VF010-70-4I-NHE; in A0 12 P; tri DQ0 13 -; pin GND 16 GND; in ~{CE} 22 C; pin 3V 32 3.3V\n"
		"IC6 SN74CBT3244CPWR; in ~{1OE} 1 GND; pas 1A1 2 M; pin GND 10 GND; pas 1B1 18 S; in ~{2OE} 19 5V; pin 5V 20 5V\n"
		"IC7 SST39VF010-70-4I-NHE; in A0 12 S; tri DQ0 13 -; pin GND 16 GND; pin 3V 32 3.3V\n"
		"IC8 W65C816S6TQG-14; bi RDY 3 3.3V; pin GND 1 GND; pin VCC 9 5V\n"
		"R1 20; pas ~ 1 M; pas ~ 2 P\nR2 10k; pas ~ 1 C; pas ~ 2 5V\nR3 10k; pas ~ 1 N; pas ~ 2 5V\n");
	AssertFaults("Boards checked: 2\nFaults: 5\n\nBad\n"
		"  High too low, IC2 pin 2: its A needs 3.5V for a high, and IC1 pin 4 gives it 3.1V\n"
		"  Supply out of range, IC3 pin 5: its VCC is on 3.3V, and a MAX9010 takes 4.5V to 5.5V\n"
		"  High too high, IC5 pin 12: its A0 takes 3.3V at most, and IC4 pin 3 gives it 5V, one of 2 pins\n"
		"  High too high, IC7 pin 12: its A0 takes 3.3V at most, and IC4 pin 3 gives it 4V\n"
		"  High too low, IC8 pin 3: its RDY needs 4V for a high, and a supply gives it 3.3V\n", "Good,Bad");

	//A pull-up of an ABT's 3.6V to 3.3V isn't too low, nor a pull-down's supply.
	WriteFaultsSchematic("Good", "J1 In; pas 1 1 A; pas 2 2 5V; pas 3 3 GND; pas 4 4 3.3V\n"
		"IC1 SN74ABT245BDBR; in DIR 1 5V; tri A0 2 A; pin GND 10 GND; tri B0 18 Q; in ~{OE} 19 GND; pin 5V 20 5V\nR1 10k; pas ~ 1 Q; pas ~ 2 3.3V\n"
		"IC2 SN74AHCT132PWR; in 1A 1 A; in 1B 2 A; out 1Y 3 M; in 2A 4 A; in 2B 5 A; out 2Y 6 N; pin GND 7 GND; pin 5V 14 5V\nR2 10k; pas ~ 1 M; pas ~ 2 GND\nR3 10k; pas ~ 1 N; pas ~ 2 5V\n");
	WriteFaultsSchematic("Bad", "J1 In; pas 1 1 A; pas 2 2 5V; pas 3 3 GND; pas 4 4 3.3V\n"
		"IC1 SN74AHCT132PWR; in 1A 1 A; in 1B 2 A; out 1Y 3 M; in 2A 4 A; in 2B 5 A; out 2Y 6 N; pin GND 7 GND; pin 5V 14 5V\n"
		"R1 10k; pas ~ 1 3.3V; pas ~ 2 M\nR2 10k; pas ~ 1 N; pas ~ 2 3.3V\nR3 10k; pas ~ 1 N; pas ~ 2 5V\n");
	AssertFaults("Boards checked: 2\nFaults: 2\n\nBad\n"
		"  Pull-up too low, R1 pin 2: it pulls M up to 3.3V, and IC1 pin 3 gives it 5V\n"
		"  Pull-up too low, R2 pin 1: it pulls N up to 3.3V, and a pull-up gives it 5V\n", "Good,Bad");
}


//////////////////////////////////////////////////////////////////////////
//
// A mark is on the fault of its kind at its pin of its part, known by the
// symbol or else by the name.  Marked faults are listed after the new ones, by
// their marks, and a mark on no fault last.  A mark set again takes the first
// one's place.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemFaultMarks(void)
{
	SKicadSchemFaultsTest	sTest;
	CFaultMarks				cMarks;
	SFaultMark				sMark;
	CChars					szReport;
	CChars					szPath;
	size					i;
	CFileUtil				cFileUtil;

	WriteFaultsSchematic("Bad", "J1 In; pas P 1 5V; pas P 2 GND\nIC1 Gate; pas 3V 5 -; pas GND 3 GND\nIC2 Gate; pas 3V 5 -; pas GND 3 GND\nIC3 Gate; pas 3V 5 -; pas GND 3 GND\n");
	WriteFaultsSchematic("Other", "J1 In; pas P 1 5V; pas P 2 GND\nIC2 Gate; pas 3V 5 -; pas GND 3 GND\n");
	sTest.Init();
	sTest.Check("Bad,Other", &szReport);
	szReport.Kill();
	AssertSize(4, sTest.cFaults.NumFaults());

	cMarks.Init();
	sMark.Init(FM_Recorded, "No supply", "IC1", "", "5", "Wrong");
	cMarks.Set(&sMark);
	sMark.szText.Set("7");
	cMarks.Set(&sMark);
	sMark.szPart.Set("IC9");
	cMarks.Set(&sMark);
	sMark.Kill();
	AssertSize(2, cMarks.NumMarks());
	for (i = 0; i < sTest.cFaults.NumFaults(); i++)
	{
		if (sTest.cFaults.GetFault(i)->szReference.Equals("IC2") && sTest.cFaults.GetFault(i)->szSchematic.EndsWith("Bad.kicad_sch"))
		{
			sTest.cFaults.GetFault(i)->GetMark(&sMark);
			AssertInt(FM_None, sMark.eMark);
			AssertString("No supply", sMark.szFault.Text());
			sMark.eMark = FM_NotAFault;
			sMark.szPart.Set("Renamed");
			sMark.szText.Set("It's left off");
			cMarks.Set(&sMark);
			sMark.Kill();
		}
	}
	AssertSize(3, cMarks.NumMarks());

	GetFullPath(&szPath, FAULT_FILES "Bad.kicad_sch");
	sTest.cFaults.SetMarks(szPath.Text(), &cMarks);
	sTest.cFaults.SetMarks("Nowhere.kicad_sch", &cMarks);
	sTest.cFaults.Sort();
	AssertSize(2, sTest.cFaults.NumFaults(FM_None));
	AssertSize(1, sTest.cFaults.NumFaults(FM_Recorded));
	AssertSize(1, sTest.cFaults.NumFaults(FM_NotAFault));
	AssertSize(1, sTest.cFaults.NumUnfoundMarks());
	szReport.Init();
	sTest.cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertTrue(szReport.Contains("\n" KICAD_SCHEM_NO_PINOUTS));
	szReport.Remove(strstr(szReport.Text(), "\n" KICAD_SCHEM_NO_PINOUTS) - szReport.Text(), szReport.Length());
	AssertString("Boards checked: 2\nFaults: 2\nRecorded: 1\nNot a fault: 1\n\n"
		"Bad\n  No supply, IC3 pin 5: nothing supplies its 3V\n\nOther\n  No supply, IC2 pin 5: nothing supplies its 3V\n\n\n"
		"Recorded\n\nBad\n  No supply, IC1 pin 5: nothing supplies its 3V (Recorded: 7)\n\n\n"
		"Not a fault\n\nBad\n  No supply, IC2 pin 5: nothing supplies its 3V (Not a fault: It's left off)\n\n"
		KICAD_SCHEM_UNFOUND_MARKS ": 1\n    Bad, No supply, IC9 pin 5 (Recorded: 7)\n", szReport.Text());
	szReport.Kill();

	sTest.cFaults.ClearMarks();
	AssertSize(4, sTest.cFaults.NumFaults(FM_None));
	AssertSize(0, sTest.cFaults.NumUnfoundMarks());
	szPath.Kill();
	sTest.Kill();

	//A sheet's fault is marked by the board it's in.
	WriteFaultsSchematic("Part", "IC1 Gate; pas 3V 5 -; pas GND 3 !GND\n");
	WriteFaultsSchematic("Drawn", "J1 In; pas P 1 5V; pas P 2 !GND\nSHEET Left Part.kicad_sch; pas IN 5V\n");
	sTest.Init();
	sTest.Check("Drawn", &szReport);
	szReport.Kill();
	AssertSize(1, sTest.cFaults.NumFaults());
	AssertTrue(sTest.cFaults.GetFault(0)->szSchematic.EndsWith("Part.kicad_sch"));
	AssertTrue(sTest.cFaults.GetFault(0)->szBoard.EndsWith("Drawn.kicad_sch"));
	GetFullPath(&szPath, FAULT_FILES "Part.kicad_sch");
	sTest.cFaults.SetMarks(szPath.Text(), &cMarks);
	AssertSize(0, sTest.cFaults.NumFaults(FM_Recorded));
	sTest.cFaults.ClearMarks();
	szPath.Kill();
	GetFullPath(&szPath, FAULT_FILES "Drawn.kicad_sch");
	sTest.cFaults.SetMarks(szPath.Text(), &cMarks);
	AssertSize(1, sTest.cFaults.NumFaults(FM_Recorded));
	AssertSize(2, sTest.cFaults.NumUnfoundMarks());

	szPath.Kill();
	cMarks.Kill();
	sTest.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// Faults that tests would find, given without running any.
//
//////////////////////////////////////////////////////////////////////////
class CTestSignalFaults : public CCircuitSignalFaults
{
public:
	SCircuitSignalFault* AddFault(ECircuitSignalFault eFault, const char* szSchematic, const char* szPlace, const char* szSymbol, const char* szPin, const char* szOtherSymbol, const char* szOtherPin)
	{
		SCircuitSignalFault*	psFault;

		psFault = NewMalloc<SCircuitSignalFault>();
		psFault->Init(eFault, szSchematic);
		psFault->sPin.szPlace.Set(szPlace);
		psFault->sPin.szPart.Set(szSymbol);
		psFault->sPin.szSymbol.Set(szSymbol);
		psFault->sPin.szPin.Set(szPin);
		psFault->sOther.szPart.Set(szOtherSymbol);
		psFault->sOther.szSymbol.Set(szOtherSymbol);
		psFault->sOther.szPin.Set(szOtherPin);
		psFault->aszPins.Add("Y");
		psFault->iLongest = NanosecondsToTime(12.34);
		psFault->szTest.Set("Reads");
		psFault->uiRow = 2;
		mapsFaults.Add(psFault);
		return psFault;
	}

	//Those added couldn't be told of.
	void SetUnchecked(void)
	{
		mapsUnchecked.Copy(&mapsFaults);
		mapsFaults.ReInit();
	}
};


//////////////////////////////////////////////////////////////////////////
//
// What tests found of the signals is a fault of the pin's schematic, wherever
// that is in the one tested: one its board has alone is its own.  A pin that
// isn't there any more is told of apart.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSignalFaults(void)
{
	SKicadSchemFaultsTest	sTest;
	CTestSignalFaults		cSignals;
	SCircuitSignalFault*	psFault;
	CArrayChars				aszUnplaced;
	CChars					szReport;
	CChars					szTop;
	CChars					szChild;
	CFileUtil				cFileUtil;

	WriteFaultsSchematic("Child", "J1 Edge; pas P 1 Q; pas P 2 E\nIC1 Gate; out Y 4 Q; in OE 1 E\nIC2 Gate; out 1Y 3 R; in CP 1 E; in D 2 E\nR1 22; pas ~ 1 Q; pas ~ 2 R\n");
	WriteFaultsSchematic("Top", "B1 Child Schematic=Child.kicad_sch; pas Q 1 Q; pas E 2 E\nIC5 Gate; out Y 4 Q; in A 2 E\nJ1 Edge; pas P 1 E\n");
	GetFullPath(&szTop, FAULT_FILES "Top.kicad_sch");
	GetFullPath(&szChild, FAULT_FILES "Child.kicad_sch");
	sTest.Init();
	sTest.Check("Top", &szReport);
	szReport.Kill();
	sTest.cFaults.Kill();
	sTest.cFaults.Init();

	cSignals.Init();
	cSignals.AddFault(CSF_Fight, szTop.Text(), "", "IC5", "4", "IC1", "4")->sOther.szPlace.Set("B1");
	psFault = cSignals.AddFault(CSF_Fight, szTop.Text(), "B1", "IC1", "4", "IC2", "3");
	psFault->sOther.szPlace.Set("B1");
	psFault->aszPins.Add("Y1");
	psFault = cSignals.AddFault(CSF_Fight, szTop.Text(), "B1", "IC1", "4", "IC5", "4");
	psFault->fOhms = 220.0f;
	psFault->bAssumed = true;
	psFault->aszPins.Add("Y1");
	psFault->aszPins.Add("Y2");
	cSignals.AddFault(CSF_Fight, szTop.Text(), "B1", "IC2", "3", "", "")->iLongest = NanosecondsToTime(900000.0);
	cSignals.AddFault(CSF_Floating, szTop.Text(), "B1", "IC1", "1", "", "")->iLongest = SIGNAL_LASTING;
	cSignals.AddFault(CSF_Floating, szChild.Text(), "", "IC1", "1", "", "")->iLongest = SIGNAL_LASTING;
	psFault = cSignals.AddFault(CSF_FloatingTaken, szTop.Text(), "B1", "IC2", "2", "IC2", "1");
	psFault->sOther.szPlace.Set("B1");
	cSignals.AddFault(CSF_Floating, szTop.Text(), "", "IC5", "9", "", "")->sPin.szPort.Set("OE");
	aszUnplaced.Init();
	AddKicadSchemSignalFaults(&cSignals, &sTest.asMachines, &sTest.cReads, &sTest.cFaults, &aszUnplaced);
	sTest.cFaults.Sort();
	szReport.Init();
	sTest.cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 0\nFaults: 5\n\nChild\n"
		"  Control floats, IC1 pin 1: OE floats until the next row (test Reads, row 3)\n"
		"  Outputs fight, IC1 pin 4: Y and B1/IC2's 1Y fight, through 22 ohms, for 12.3ns, as does 1 more pin (test Reads, row 3); "
		"Y and IC5's Y fight, through 220 ohms, for 12.3ns, as do 2 more pins, unconfirmed: how long a pin takes to let go isn't measured (test Reads, row 3)\n"
		"  Input floats, IC2 pin 2: D floats as CP takes it in (test Reads, row 3)\n"
		"  Outputs fight, IC2 pin 3: 1Y fights the supply it's on for 900000.0ns (test Reads, row 3)\n\nTop\n"
		"  Outputs fight, IC5 pin 4: Y and B1/IC1's Y fight for 12.3ns (test Reads, row 3)\n", szReport.Text());
	szReport.Kill();
	AssertSize(1, aszUnplaced.NumElements());
	AssertString("Control floats: Top, IC5's OE", aszUnplaced.GetText(0));
	aszUnplaced.Kill();
	cSignals.Kill();
	sTest.Kill();
	szChild.Kill();
	szTop.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// What a machine's test found is a fault of the schematic of the board it's
// on, and a place of one that the board's own test found.  What a test found
// of a circuit drawn in LogiCim is no schematic's.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemMachineSignals(void)
{
	SKicadSchemFaultsTest	sTest;
	CTestSignalFaults		cSignals;
	SKicadSchemMachine*		psMachine;
	CArrayChars				aszUnplaced;
	CArrayChars				aszUnchecked;
	CChars					szReport;
	CChars					szTop;
	CChars					szChild;
	CFileUtil				cFileUtil;
	size					i;

	WriteFaultsSchematic("Child", "J1 Edge; pas P 1 Q; pas P 2 E\nIC1 Gate; out Y 4 Q; in OE 1 E\n");
	WriteFaultsSchematic("Top", "B1 Child Schematic=Child.kicad_sch; pas Q 1 Q; pas E 2 E\nIC5 Gate; out Y 4 Q; in A 2 E\nJ1 Edge; pas P 1 E\n");
	GetFullPath(&szTop, FAULT_FILES "Top.kicad_sch");
	GetFullPath(&szChild, FAULT_FILES "Child.kicad_sch");
	sTest.Init();
	psMachine = sTest.asMachines.Add();
	psMachine->Init("Machine.xml");
	psMachine->AddBoard("Main", szTop.Text());

	cSignals.Init();
	cSignals.AddFault(CSF_Floating, szChild.Text(), "", "IC1", "1", "", "")->iLongest = SIGNAL_LASTING;
	cSignals.AddFault(CSF_Floating, "Machine.xml", "Main/B1", "IC1", "1", "", "");
	cSignals.AddFault(CSF_Fight, "Machine.xml", "Main", "IC5", "4", "IC1", "4")->sOther.szPlace.Set("Main/B1");
	cSignals.AddFault(CSF_Floating, "Drawn.xml", "", "IC1", "1", "", "");
	aszUnplaced.Init();
	AddKicadSchemSignalFaults(&cSignals, &sTest.asMachines, &sTest.cReads, &sTest.cFaults, &aszUnplaced);
	AssertSize(0, aszUnplaced.NumElements());
	aszUnplaced.Kill();
	sTest.cFaults.Sort();
	szReport.Init();
	sTest.cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 0\nFaults: 2\n\nChild\n"
		"  Control floats, IC1 pin 1: OE floats until the next row (test Reads, row 3)\n\nTop\n"
		"  Outputs fight, IC5 pin 4: Y and Main/B1/IC1's Y fight for 12.3ns (test Reads, row 3)\n", szReport.Text());
	szReport.Kill();

	//Nor is what couldn't be told of one.
	cSignals.SetUnchecked();
	for (i = 0; i < cSignals.NumUnchecked(); i++)
	{
		cSignals.GetUnchecked(i)->eFault = CSF_NoTimes;
	}
	aszUnchecked.Init();
	GetKicadSchemSignalsUnchecked(&cSignals, &sTest.asMachines, &aszUnchecked);
	AssertSize(3, aszUnchecked.NumElements());
	AssertString("Machine, Main/B1/IC1 (): the times it needs aren't known", aszUnchecked.GetText(1));
	aszUnchecked.Kill();
	cSignals.Kill();
	sTest.Kill();
	szChild.Kill();
	szTop.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// Inputs too close together, by what they had and what their chip needs, and
// what couldn't be told of.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSignalTimes(void)
{
	SKicadSchemFaultsTest	sTest;
	CTestSignalFaults		cSignals;
	SCircuitSignalFault*	psFault;
	CArrayChars				aszTexts;
	CChars					szReport;
	CChars					szTop;
	CFileUtil				cFileUtil;
	size					i;

	WriteFaultsSchematic("Times", "IC1 Gate; in D 2 D; in CP 1 E; in MR 3 M; out Y 4 Q\nJ1 Edge; pas P 1 D; pas P 2 E; pas P 3 M; pas P 4 Q\n");
	GetFullPath(&szTop, FAULT_FILES "Times.kicad_sch");
	sTest.Init();
	sTest.Check("Times", &szReport);
	szReport.Kill();
	sTest.cFaults.Kill();
	sTest.cFaults.Init();

	cSignals.Init();
	for (i = 0; i < 5; i++)
	{
		psFault = cSignals.AddFault((i < 2) ? CSF_Setup : (ECircuitSignalFault)(CSF_Setup + i - 1), szTop.Text(), "", "IC1", (i == 4) ? "3" : "2", (i == 4) ? "" : "IC1", (i == 4) ? "" : "1");
		psFault->iNeeded = NanosecondsToTime((i == 3) ? 20.0 : 2.0);
		psFault->iLongest = NanosecondsToTime(1.4);
		psFault->bRising = (i != 1);
		psFault->sPin.szPort.Set("D0");
		psFault->sOther.szPort.Set("Clock");
	}
	psFault->aszPins.Add("Y1");
	aszTexts.Init();
	AddKicadSchemSignalFaults(&cSignals, &sTest.asMachines, &sTest.cReads, &sTest.cFaults, &aszTexts);
	AssertSize(0, aszTexts.NumElements());
	sTest.cFaults.Sort();
	szReport.Init();
	sTest.cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 0\nFaults: 3\n\nTimes\n"
		"  Setup too short, IC1 pin 2: D changes 0.6ns before CP rises and needs 2.0ns (test Reads, row 3); "
		"D changes 0.6ns before CP falls and needs 2.0ns (test Reads, row 3); D changes 1.4ns into a write of 20.0ns, before CP rises (test Reads, row 3)\n"
		"  Hold too short, IC1 pin 2: D changes 0.6ns after CP rises and needs 2.0ns (test Reads, row 3)\n"
		"  Pulse too short, IC1 pin 3: MR is low for 0.6ns and needs 2.0ns, as does 1 more pin (test Reads, row 3)\n", szReport.Text());
	szReport.Kill();

	cSignals.SetUnchecked();
	psFault = cSignals.GetUnchecked(4);
	psFault->eFault = CSF_NoTimes;
	psFault->szPart.Set("74HC574");
	GetKicadSchemSignalsUnchecked(&cSignals, &sTest.asMachines, &aszTexts);
	AssertSize(5, aszTexts.NumElements());
	AssertString("Times, IC1 (74HC574): the times it needs aren't known", aszTexts.GetText(0));
	AssertString("Times, IC1's D0 changes 0.6ns after Clock rises and needs 2.0ns, but only as several inputs are driven at once (test Reads, row 3)", aszTexts.GetText(1));
	aszTexts.Kill();
	cSignals.Kill();
	sTest.Kill();
	szTop.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// What a reset leaves as it powered up is a fault with the control it reaches,
// and data is listed apart, unless its chip has a fault for it.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemPowerUps(void)
{
	SKicadSchemFaultsTest	sTest;
	CTestSignalFaults		cSignals;
	CArrayChars				aszTexts;
	CChars					szReport;
	CChars					szTop;
	CFileUtil				cFileUtil;
	size					i;

	WriteFaultsSchematic("Resets", "IC1 Gate; in D 2 D; in CP 1 E; out Y 4 Q\nIC2 Gate; in OE 1 Q; out Y 4 R\nJ1 Edge; pas P 1 D; pas P 2 E; pas P 3 R\n");
	GetFullPath(&szTop, FAULT_FILES "Resets.kicad_sch");
	sTest.Init();
	sTest.Check("Resets", &szReport);
	szReport.Kill();
	sTest.cFaults.Kill();
	sTest.cFaults.Init();

	cSignals.Init();
	cSignals.AddFault(CSF_NotReset, szTop.Text(), "", "IC1", "4", "IC2", "1");
	cSignals.AddFault(CSF_NotReset, szTop.Text(), "", "IC2", "4", "", "")->aszPins.Add("Y1");
	aszTexts.Init();
	AddKicadSchemSignalFaults(&cSignals, &sTest.asMachines, &sTest.cReads, &sTest.cFaults, &aszTexts);
	AssertSize(0, aszTexts.NumElements());
	sTest.cFaults.Sort();
	szReport.Init();
	sTest.cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 0\nFaults: 2\n\nResets\n"
		"  Not reset, IC1 pin 4: Y is still as it powered up after a reset, which reaches IC2's OE (test Reads, row 3)\n"
		"  Not reset, IC2 pin 4: Y is still as it powered up after a reset, as is 1 more pin (test Reads, row 3)\n", szReport.Text());
	szReport.Kill();

	cSignals.SetUnchecked();
	cSignals.AddFault(CSF_NotReset, szTop.Text(), "", "IC1", "4", "", "");
	for (i = 0; i < 2; i++)
	{
		cSignals.GetUnchecked(i)->eFault = CSF_PowerUpData;
		cSignals.GetUnchecked(i)->sPin.szPort.Set("Y");
	}
	GetKicadSchemPowerUpData(&cSignals, &aszTexts);
	AssertSize(1, aszTexts.NumElements());
	AssertString("Resets, IC2's Y and 1 more pin (test Reads, row 3)", aszTexts.GetText(0));
	aszTexts.ReInit();
	GetKicadSchemSignalsUnchecked(&cSignals, &sTest.asMachines, &aszTexts);
	AssertSize(0, aszTexts.NumElements());
	aszTexts.Kill();
	cSignals.Kill();
	sTest.Kill();
	szTop.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "Faults");
}


//////////////////////////////////////////////////////////////////////////
//
// A chip that switched at one of its places isn't told of, and a board's others
// are together.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemStillChips(void)
{
	CTestSignalFaults	cSignals;
	CArrayChars			aszChips;

	cSignals.Init();
	cSignals.AddChip("Boards/Top.kicad_sch", "IC10", false);
	cSignals.AddChip("Boards/Child.kicad_sch", "IC1", false);
	cSignals.AddChip("Boards/Top.kicad_sch", "IC2", false);
	cSignals.AddChip("Boards/Child.kicad_sch", "IC1", true);
	cSignals.AddChip("Boards/Child.kicad_sch", "IC1", false);
	cSignals.AddChip("Boards/Child.kicad_sch", "IC3", false);
	aszChips.Init();
	GetKicadSchemStillChips(&cSignals, &aszChips);
	AssertSize(2, aszChips.NumElements());
	AssertString("Child: IC3", aszChips.GetText(0));
	AssertString("Top: IC2, IC10", aszChips.GetText(1));
	aszChips.Kill();
	cSignals.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemFaults(void)
{
	BeginTests();
	NumberInit();

	TestKicadSchemDesignNets();
	TestKicadSchemSupplies();
	TestKicadSchemFaultPlaces();
	TestKicadSchemDesignRepeatedPins();
	TestKicadSchemInputs();
	TestKicadSchemOutputs();
	TestKicadSchemMachineNets();
	TestKicadSchemSignals();
	TestKicadSchemGrounds();
	TestKicadSchemBuses();
	TestKicadSchemBusTurnedAlone();
	TestKicadSchemPinouts();
	TestKicadSchemLevels();
	TestKicadSchemFaultMarks();
	TestKicadSchemSignalFaults();
	TestKicadSchemMachineSignals();
	TestKicadSchemSignalTimes();
	TestKicadSchemPowerUps();
	TestKicadSchemStillChips();

	NumberKill();
	TestStatistics();
}

