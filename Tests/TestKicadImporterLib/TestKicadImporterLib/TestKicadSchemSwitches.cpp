#include "BaseLib/FileUtil.h"
#include "MicroprocessorLib/ContactSwitch.h"
#include "MicroprocessorLib/PowerSource.h"
#include "MicroprocessorLib/SegmentDisplay.h"
#include "MicroprocessorLib/SwitchDebouncer.h"
#include "TestKicadSchemBoard.h"
#include "TestKicadSchemMaker.h"


#define KICAD_SCHEM_SWITCHES		"Output" _FS_ "Switches.kicad_sch"


//////////////////////////////////////////////////////////////////////////
//
// The pins of the symbols each view's ports are.
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemSwitchPins(SKicadSchemTestBoard* psBoard, const char* szName, const char* szExpected)
{
	CComponentView*	pcView;
	CChars			szPins;
	CChars			szNumber;
	size			i;

	pcView = psBoard->GetView(szName);
	AssertNotNull(pcView);
	szPins.Init();
	for (i = 0; i < pcView->NumPortViews(); i++)
	{
		szNumber.Init();
		if (pcView->GetSchematicPin(pcView->GetPortView(i)->GetPortName(0), &szNumber))
		{
			szPins.AppendList(szPins.Empty() ? "" : " ", pcView->GetPortView(i)->GetPortName(0), "=", szNumber.Text(), NULL);
		}
		szNumber.Kill();
	}
	AssertString(szExpected, szPins.Text());
	szPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Each of the HCP65's switches, its switch debouncer and its low side switch.
// S1's second pin is the one that's wired.  Pressed, it takes OUT low 50ms
// later.  S2 open, R1 holds the low side switch on, and the display's two digits
// light.  The other display is common anode, so nothing lights it from a
// cathode's low.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSwitchParts(void)
{
	SKicadSchemTestBoard	sBoard;
	CContactSwitch*			pcButton;
	CContactSwitch*			pcEnable;
	CSwitchDebouncer*		pcDebouncer;
	CSegmentDisplay*		pcSeven;
	CSegmentDisplay*		pcFourteen;
	CFileUtil				cFileUtil;

	WriteTestSchematic(KICAD_SCHEM_SWITCHES, "S1 DTS-62N-V; pas C1 1 -; pas C2 2 GND; pas N1 3 IN; pas N2 4 -\n"
		"IC1 MAX6816EUS+T; pin GND 1 GND; in IN 2 IN; out OUT 3 OUT; pin VCC 4 3.3V\n"
		"S2 NDS-02V; pas COM_1 1 GND; pas COM_2 2 GND; pas NO_2 3 B; pas NO_1 4 A\nR1 10k; pas ~ 1 A; pas ~ 2 3.3V\n"
		"IC2 BV1LB150FJ-CE2; pas Source 1 GND; pas Source 2 GND; pas Source 3 GND; in IN 4 A; pas Drain 5 CATHODE; pas Drain 6 CATHODE; pas Drain 7 CATHODE; pas Drain 8 CATHODE\n"
		"S3 218-6LPST; pas ~ 1 3.3V; pas ~ 2 3.3V; pas ~ 3 3.3V; pas ~ 4 3.3V; pas ~ 5 3.3V; pas ~ 6 3.3V; pas ~ 7 H0; pas ~ 8 H1; pas ~ 9 H2; pas ~ 10 H3; pas ~ 11 H4; pas ~ 12 H5\n"
		"S4 GPTS203211B; pas 1 1 5V; pas 2 2 ON\n"
		"DS1 KCDC03-123; pas B-Seg_{(Left)} 16 5V; pas Cathode_{(Left)} 3 CATHODE; pas Cathode_{(Left)} 18 CATHODE; pas Dot_{(Right)} 10 5V; pas A-Seg_{(Right)} 12 5V; pas Cathode_{(Right)} 8 CATHODE\n"
		"DS2 KCPSA04-107; pas A-Seg 1 5V; pas P-Seg 2 5V; pas Dot 3 5V; pas Cathode 14 CATHODE\n");
	sBoard.Init(KICAD_SCHEM_SWITCHES, "Switches");
	AssertSize(0, sBoard.cConverter.GetCounts()->uiPlaceholders);
	AssertKicadSchemSwitchPins(&sBoard, "S1", "A=2 B=3");
	AssertKicadSchemSwitchPins(&sBoard, "S2", "1A=1 1B=4 2A=2 2B=3");
	AssertKicadSchemSwitchPins(&sBoard, "S3", "1A=1 1B=12 2A=2 2B=11 3A=3 3B=10 4A=4 4B=9 5A=5 5B=8 6A=6 6B=7");
	AssertKicadSchemSwitchPins(&sBoard, "S4", "A=1 B=2");
	AssertKicadSchemSwitchPins(&sBoard, "IC1", "IN=2 OUT=3");
	AssertKicadSchemSwitchPins(&sBoard, "IC2", "IN=4 DRAIN=5 SOURCE=1");
	AssertKicadSchemSwitchPins(&sBoard, "DS1", "1B=16 1COM=3 2A=12 2DP=10 2COM=8");
	AssertKicadSchemSwitchPins(&sBoard, "DS2", "A=1 P=2 DP=3 COM=14");

	pcButton = (CContactSwitch*)sBoard.Get("S1");
	pcEnable = (CContactSwitch*)sBoard.Get("S2");
	pcDebouncer = (CSwitchDebouncer*)sBoard.Get("IC1");
	pcSeven = (CSegmentDisplay*)sBoard.Get("DS1");
	pcFourteen = (CSegmentDisplay*)sBoard.Get("DS2");
	sBoard.RunTo(100000000);
	AssertFloat(3.1f, pcDebouncer->GetSwitchDebouncerPins()->GetOut()->GetVoltageOut(sBoard.pSimulation->GetTime()), 3);
	AssertLongLongIntHex(0x0281, pcSeven->GetLit(sBoard.pSimulation->GetTime()));
	AssertLongLongIntHex(0, pcFourteen->GetLit(sBoard.pSimulation->GetTime()));

	pcButton->SetClosed(sBoard.pSimulation->GetTimeline(), 1);
	pcEnable->SetClosed(sBoard.pSimulation->GetTimeline(), 1);
	sBoard.RunTo(140000000);
	AssertFloat(3.1f, pcDebouncer->GetSwitchDebouncerPins()->GetOut()->GetVoltageOut(sBoard.pSimulation->GetTime()), 3);
	AssertLongLongIntHex(0, pcSeven->GetLit(sBoard.pSimulation->GetTime()));
	sBoard.RunTo(160000000);
	AssertFloat(0.2f, pcDebouncer->GetSwitchDebouncerPins()->GetOut()->GetVoltageOut(sBoard.pSimulation->GetTime()), 3);

	sBoard.Kill();
	cFileUtil.Delete(KICAD_SCHEM_SWITCHES);
}


//////////////////////////////////////////////////////////////////////////
//
// A switching regulator converted, with its feedback resistors' values and its
// output net's name, enabled from another supply.
//
//////////////////////////////////////////////////////////////////////////
static void InitTestSwitchingRegulator(SKicadSchemTestBoard* psBoard, const char* szUpper, const char* szLower, const char* szOutput)
{
	CChars	szBoard;

	szBoard.Init();
	szBoard.AppendList("IC1 AP63301WU-7; pas FB 1 FB; pas EN 2 5V; pin VIN 3 12V; pin GND 4 GND; pas SW 5 SW; pas BST 6 -\nL1 6.8uH; pas 1 1 SW; pas 2 2 ", szOutput,
		"\nR1 ", szUpper, "; pas ~ 1 ", szOutput, "; pas ~ 2 FB\nR2 ", szLower, "; pas ~ 1 FB; pas ~ 2 GND\n"
		"J1 Out; pas P 1 ", szOutput, "; pas P 2 GND; pas P 3 12V; pas P 4 5V\n", NULL);
	WriteTestSchematic(KICAD_SCHEM_SWITCHES, szBoard.Text());
	szBoard.Kill();
	psBoard->Init(KICAD_SCHEM_SWITCHES, "Feedback");
}


//////////////////////////////////////////////////////////////////////////
//
// A switching regulator's voltage is what its feedback resistors set, whatever
// its output's name looks like: W65C816V isn't 65V.  The name says it if a
// resistor's value can't be read, and it isn't a Regulator if that doesn't.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSwitchingRegulatorFeedback(void)
{
	SKicadSchemTestBoard	sBoard;
	CFileUtil				cFileUtil;

	InitTestSwitchingRegulator(&sBoard, "56KΩ", "10KΩ", "W65C816V");
	AssertSize(0, sBoard.cConverter.GetCounts()->uiPlaceholders);
	AssertSize(1, sBoard.cConverter.GetCounts()->uiRegulators);
	sBoard.RunTo(10000000);
	AssertFloat(5.28f, sBoard.Voltage((CPowerSource*)sBoard.Get("IC1")), 3);
	sBoard.Kill();

	InitTestSwitchingRegulator(&sBoard, "R_0805", "10K", "3.3V");
	AssertSize(1, sBoard.cConverter.GetCounts()->uiRegulators);
	sBoard.RunTo(10000000);
	AssertFloat(3.3f, sBoard.Voltage((CPowerSource*)sBoard.Get("IC1")), 3);
	sBoard.Kill();

	InitTestSwitchingRegulator(&sBoard, "R_0805", "10K", "OUTPUT");
	AssertSize(1, sBoard.cConverter.GetCounts()->uiPlaceholders);
	AssertSize(0, sBoard.cConverter.GetCounts()->uiRegulators);
	sBoard.Kill();
	cFileUtil.Delete(KICAD_SCHEM_SWITCHES);
}


//////////////////////////////////////////////////////////////////////////
//
// A switching regulator's output is beyond its inductor, on at 4ms.  One whose
// enable isn't on a supply isn't a Regulator.  A P-channel transistor whose
// gate a resistor holds at ground is a wire, and isn't without it.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemSwitchingRegulator(void)
{
	SKicadSchemTestBoard	sBoard;
	CPowerSource*			pcRegulator;
	CFileUtil				cFileUtil;

	WriteTestSchematic(KICAD_SCHEM_SWITCHES, "Q1 SUD50P04-08-BE3; pas G 1 GATE; pas D 2 SOCKET; pas S 3 18V\nR1 10K; pas ~ 1 GND; pas ~ 2 GATE\n"
		"U1 AP63300WU-7; pas FB 1 FB; pas EN 2 18V; pin VIN 3 18V; pin GND 4 GND; pas SW 5 SW; pas BST 6 -\nL1 10uH; pas 1 1 SW; pas 2 2 12V_{0}\n"
		"J1 Out; pas P 1 12V_{0}; pas P 2 GND; pas P 3 SOCKET\n");
	sBoard.Init(KICAD_SCHEM_SWITCHES, "Switching");
	AssertSize(0, sBoard.cConverter.GetCounts()->uiPlaceholders);
	AssertSize(1, sBoard.cConverter.GetCounts()->uiRegulators);
	pcRegulator = (CPowerSource*)sBoard.Get("U1");
	sBoard.RunTo(10000000);
	AssertFloat(12.0f, sBoard.Voltage(pcRegulator), 3);
	sBoard.Kill();

	WriteTestSchematic(KICAD_SCHEM_SWITCHES, "Q1 SUD50P04-08-BE3; pas G 1 GATE; pas D 2 SOCKET; pas S 3 18V\n"
		"U1 AP63300WU-7; pas FB 1 FB; pas EN 2 ENABLE; pin VIN 3 18V; pin GND 4 GND; pas SW 5 SW; pas BST 6 -\nL1 10uH; pas 1 1 SW; pas 2 2 12V_{0}\n"
		"J1 Out; pas P 1 12V_{0}; pas P 2 GND; pas P 3 SOCKET\n");
	sBoard.Init(KICAD_SCHEM_SWITCHES, "Not Switching");
	AssertSize(2, sBoard.cConverter.GetCounts()->uiPlaceholders);
	AssertSize(0, sBoard.cConverter.GetCounts()->uiRegulators);
	sBoard.Kill();
	cFileUtil.Delete(KICAD_SCHEM_SWITCHES);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemSwitches(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestKicadSchemSwitchParts();
	TestKicadSchemSwitchingRegulator();
	TestKicadSchemSwitchingRegulatorFeedback();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

