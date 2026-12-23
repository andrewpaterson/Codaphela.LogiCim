#include "BaseLib/FileUtil.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadImporterLib/KicadSchemCheck.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaults.h"
#include "TestLib/Assert.h"
#include "TestKicadSchemMaker.h"


#define FAULT_FILES	"Output" _FS_ "Faults" _FS_


//The schematics written to Output/Faults, read as the checks read them.
struct SKicadSchemFaultsTest
{
	CKicadPathVariables	cVariables;
	CKicadSchemReads	cReads;
	CKicadSchemFaults	cFaults;

	void Init(void)
	{
		cVariables.Init();
		cReads.Init(&cVariables, NULL);
		cFaults.Init();
	}

	void Kill(void)
	{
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
		CArrayKicadSchemMachine	asMachines;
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
		asMachines.Init();
		AssertTrue(CheckKicadSchematics(&aszPaths, &asMachines, &cReads, &cFaults, &aszNotRead));
		asMachines.Kill();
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
// those written, szExpected after its count of boards.
//
//////////////////////////////////////////////////////////////////////////
static void AssertFaults(const char* szExpected, const char* szNames)
{
	SKicadSchemFaultsTest	sTest;
	CChars					szReport;
	CFileUtil				cFileUtil;

	sTest.Init();
	sTest.Check(szNames, &szReport);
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
	CheckKicadSchemDesign(&cDesign, &cFaults);
	cFaults.Sort();
	szReport.Init();
	cFaults.GetReport(&szReport);
	szReport.Replace("\r", "");
	AssertString("Boards checked: 1\nFaults: 2\n\nCard\n  Not driven, IC1 pin 2: nothing drives or pulls its B\n\nMain\n  Outputs joined, IC6 pin 2: its Y is joined to IC1 pin 3 of Card, and both are always on\n", szReport.Text());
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
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemFaults(void)
{
	BeginTests();

	TestKicadSchemDesignNets();
	TestKicadSchemSupplies();
	TestKicadSchemFaultPlaces();
	TestKicadSchemDesignRepeatedPins();
	TestKicadSchemInputs();
	TestKicadSchemOutputs();
	TestKicadSchemMachineNets();

	TestStatistics();
}

