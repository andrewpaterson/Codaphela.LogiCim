#include "BaseLib/FileUtil.h"
#include "BaseLib/StringHelper.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadImporterLib/KicadSchemDesign.h"
#include "KicadImporterLib/KicadSchemFaults.h"
#include "KicadImporterLib/KicadSchemSupplyCheck.h"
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
		CArrayChars	aszNotRead;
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
		AssertTrue(CheckKicadSchematics(&aszPaths, &cReads, &cFaults, &aszNotRead));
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
		"IC2 Gate; pas 3V 5 VA; pas GND 3 GND\nQ1 Fet; pas S 1 5V; pas D 2 SW\nIC3 Gate; pas VCC 5 SW; pas GND 3 GND; nc VCC 6 -; out OUT 7 Y\nIC4 Osc; pas VCC 5 5V; pas GND 3 GND; out OUT 7 Y\n"
		"S1 Power; pas ~ 1 5V; pas ~ 2 ON\nIC5 Gate; pas VCC 5 ON; pas GND 3 GND\n");
	AssertFaults("Boards checked: 1\nFaults: 0\n", "Good");

	WriteFaultsSchematic("Bad", "J1 In; pas P 1 5V; pas P 2 GND\nIC10 Gate; pas 3V 5 -; pas GND 3 -; in A 1 -\nIC2 Gate; pas VCC(A) 1 RAIL; pas VCC(B) 2 RAIL; pas GND 3 5V\nIC3 Gate; pas 3V 1 GND; pas GND 2 GND\n"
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
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemFaults(void)
{
	BeginTests();

	TestKicadSchemDesignNets();
	TestKicadSchemSupplies();
	TestKicadSchemFaultPlaces();

	TestStatistics();
}

