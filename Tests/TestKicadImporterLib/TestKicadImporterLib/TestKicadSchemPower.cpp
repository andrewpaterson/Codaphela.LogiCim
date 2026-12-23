#include "TestKicadSchemBoard.h"


#define KICAD_SCHEM_POWER_RESET_BOARD		"Input" _FS_ "Kicad" _FS_ "Computer" _FS_ "Main" _FS_ "Processor Reset Device" _FS_ "Processor Reset Device.kicad_sch"
#define KICAD_SCHEM_TWO_SUPPLIES			"Input" _FS_ "Two Supplies.kicad_sch"


CLogicPort* TestKicadSchemPassivesDriveTrace(SKicadSchemTestBoard* psBoard, CTrace* pcTrace, const char* szFamily, float32 fVcc, bool bValue);
CLogicPort* TestKicadSchemPassivesDrive(SKicadSchemTestBoard* psBoard, const char* szPin, const char* szFamily, float32 fVcc, bool bValue);


//A pin of a board and what it's driven to.
struct SKicadSchemTestDrive
{
	const char*		szPin;
	bool			bValue;
};


//////////////////////////////////////////////////////////////////////////
//
// Power and Reset switched on: the 18V input rises over 1ms, its L7812
// (dropout 2V) comes on at 14V and rises over 1ms, its LD1117S50C
// (dropout 1.1V) on at 12V's 6.1V, so 5V passes the DS1813's 4.35V at
// about 2.2ms, and the DS1813 lets its reset go 150ms after that.  Its
// 74LVC1G17 (IC4), on 5V, buffers the reset onto ~{Reset}_{5V}.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemPowerAndReset(void)
{
	SKicadSchemTestBoard	sBoard;
	CPowerSource*			pc18V;
	CPowerSource*			pc12V;
	CPowerSource*			pc5V;
	CPowerSource*			pc3V3;
	CResetSupervisor*		pcSupervisor;
	CIntegratedCircuit*		pcBuffer;
	CLogicPort*				pcReset5V;

	sBoard.Init("Input" _FS_ "Power and Reset.kicad_sch", "Power and Reset");
	pcBuffer = (CIntegratedCircuit*)sBoard.Get("IC4");
	AssertNotNull(pcBuffer);
	pcReset5V = (CLogicPort*)pcBuffer->GetPort("Output");
	AssertNotNull(pcReset5V);
	pc18V = (CPowerSource*)sBoard.Get("18V");
	pc12V = (CPowerSource*)sBoard.Get("IC1");
	pc5V = (CPowerSource*)sBoard.Get("IC2");
	pc3V3 = (CPowerSource*)sBoard.Get("IC5");
	pcSupervisor = (CResetSupervisor*)sBoard.Get("IC3");
	AssertNotNull(pc18V);
	AssertNotNull(pc12V);
	AssertNotNull(pc5V);
	AssertNotNull(pc3V3);
	AssertNotNull(pcSupervisor);
	AssertNotNull(pc12V->GetFeedPort());
	AssertTrue(pc12V->GetFeedPort()->GetTrace() == pc18V->GetPowerOutPort()->GetTrace());
	AssertTrue(pc5V->GetFeedPort()->GetTrace() == pc12V->GetPowerOutPort()->GetTrace());
	AssertNotNull(pc12V->GetGroundPort()->GetTrace());
	AssertTrue(pc5V->GetGroundPort()->GetTrace() == pc12V->GetGroundPort()->GetTrace());
	AssertTrue(pcSupervisor->GetPins()->GetVoltageCommon()->GetTrace() == pc5V->GetPowerOutPort()->GetTrace());
	AssertTrue(sBoard.pSimulation->IsPoweringUp());
	AssertFloat(0.0f, sBoard.Voltage(pc18V), 3);

	sBoard.RunTo(700000);
	AssertFalse(pc12V->IsOn());
	sBoard.RunTo(900000);
	AssertTrue(pc12V->IsOn());
	AssertFalse(pc5V->IsOn());
	sBoard.RunTo(1400000);
	AssertTrue(pc5V->IsOn());
	AssertTrue(pc3V3->IsOn());
	sBoard.RunTo(3000000);
	AssertFloat(18.0f, sBoard.Voltage(pc18V), 3);
	AssertFloat(12.0f, sBoard.Voltage(pc12V), 3);
	AssertFloat(5.0f, sBoard.Voltage(pc5V), 3);
	AssertFloat(3.3f, sBoard.Voltage(pc3V3), 3);
	AssertTrue(pcSupervisor->IsAsserting());
	AssertTrue(sBoard.pSimulation->IsPoweringUp());
	AssertInt(TV_Low, pcReset5V->Read(sBoard.pSimulation->GetTimeline()).eValue);

	sBoard.RunTo(150000000);
	AssertTrue(pcSupervisor->IsAsserting());
	sBoard.RunTo(153000000);
	AssertFalse(pcSupervisor->IsAsserting());
	AssertFalse(sBoard.pSimulation->IsPoweringUp());
	AssertInt(TV_High, pcReset5V->Read(sBoard.pSimulation->GetTimeline()).eValue);

	sBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The Processor Reset Device's 5V comes in on its connector's labels, its
// AP7365 makes 3.3V from it (on at 3.6V, 200us to rise), its DS1813 holds
// ~{Reset Switch} low for 150ms after 5V passes 4.35V, and its 74LVC14
// (IC7), on 3.3V, inverts it onto Reset_{1}: high while reset is held, low
// after.  R1 (20 ohm into C18's 10pF, 0.2ns) joins Reset_{1} to
// Reset_{2}, which IC7 inverts again onto ~{Reset}, to the connector.
//
// As drawn, the board also holds itself in reset: IC3, a NOR of ~{WD} and
// the decoder's ~{Y0}, is only high while the device is written, and low
// enables IC8 to pull ~{Reset Switch} low.  So reset is released only once
// a write to the device's address 8 is held on its connector.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemProcessorResetDevice(void)
{
	SKicadSchemTestBoard	sBoard;
	CPowerSource*			pc3V3;
	CResetSupervisor*		pcSupervisor;
	CIntegratedCircuit*		pcInverters;
	CLogicPort*				pcReset1;
	CLogicPort*				pcReset;
	size					i;
	SKicadSchemTestDrive	asWrite[] = { { "~{Device Select}", false }, { "~{WD}", false }, { "A0", false }, { "A1", false }, { "A2", false }, { "A3", true }, { "A4", false } };

	sBoard.Init(KICAD_SCHEM_POWER_RESET_BOARD, "Processor Reset Device");
	pc3V3 = (CPowerSource*)sBoard.Get("IC6");
	pcSupervisor = (CResetSupervisor*)sBoard.Get("IC2");
	pcInverters = (CIntegratedCircuit*)sBoard.Get("IC7");
	AssertNotNull(pc3V3);
	AssertNotNull(pcSupervisor);
	AssertNotNull(pcInverters);
	AssertNotNull(pc3V3->GetFeedPort());
	AssertTrue(pcInverters->GetPins()->GetVoltageCommon()->GetTrace() == pc3V3->GetPowerOutPort()->GetTrace());
	pcReset1 = (CLogicPort*)pcInverters->GetPort("1Y");
	AssertNotNull(pcReset1);
	pcReset = (CLogicPort*)pcInverters->GetPort("2Y");
	AssertNotNull(pcReset);
	AssertSize(1, sBoard.cConverter.GetCounts()->uiSeriesResistors);

	sBoard.RunTo(3000000);
	AssertFloat(3.3f, sBoard.Voltage(pc3V3), 3);
	AssertTrue(pcInverters->IsPowered(sBoard.pSimulation->GetTime()));
	AssertTrue(pcSupervisor->IsAsserting());
	AssertInt(TV_High, pcReset1->Read(sBoard.pSimulation->GetTimeline()).eValue);
	AssertInt(TV_Low, pcReset->Read(sBoard.pSimulation->GetTimeline()).eValue);

	sBoard.RunTo(155000000);
	AssertFalse(pcSupervisor->IsAsserting());
	AssertInt(TV_High, pcReset1->Read(sBoard.pSimulation->GetTimeline()).eValue);
	AssertInt(TV_Low, pcReset->Read(sBoard.pSimulation->GetTimeline()).eValue);

	for (i = 0; i < sizeof(asWrite) / sizeof(SKicadSchemTestDrive); i++)
	{
		TestKicadSchemPassivesDrive(&sBoard, asWrite[i].szPin, "LVC", 3.3f, asWrite[i].bValue);
	}
	sBoard.RunTo(156000000);
	AssertInt(TV_Low, pcReset1->Read(sBoard.pSimulation->GetTimeline()).eValue);
	AssertInt(TV_High, pcReset->Read(sBoard.pSimulation->GetTimeline()).eValue);
	AssertFalse(sBoard.pSimulation->IsPoweringUp());

	sBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A part with two supplies, one numbered from 1 with its power pins on a
// unit of their own, and one whose enables are named by the side they're of,
// in a row: IC1, a 74LVC4245 from 5V to 3.3V, IC2, a 74LCX540, and IC3, a
// 74LVC543 passing A to B.  5V on In comes out of IC1 at 3.3V and low from
// IC2 and IC3.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemTwoSupplies(void)
{
	SKicadSchemTestBoard		sBoard;
	CIntegratedCircuitView*		pcView;
	CIntegratedCircuit*			pcTranslator;
	CIntegratedCircuit*			pcInverter;
	CIntegratedCircuit*			pcLatched;
	CTrace*						pcThree;
	CTrace*						pcOut;

	sBoard.Init(KICAD_SCHEM_TWO_SUPPLIES, "Two Supplies");
	AssertSize(0, sBoard.cConverter.GetCounts()->uiPlaceholders);
	pcTranslator = (CIntegratedCircuit*)sBoard.Get("IC1");
	pcInverter = (CIntegratedCircuit*)sBoard.Get("IC2");
	pcLatched = (CIntegratedCircuit*)sBoard.Get("IC3");
	AssertNotNull(pcTranslator);
	AssertNotNull(pcInverter);
	AssertNotNull(pcLatched);
	pcView = sBoard.GetView("IC1")->GetIntegratedCircuitView();
	AssertTrue(pcView->HasTwoSupplies());
	AssertString("+5V", pcView->GetVccRail());
	AssertString("+3V3", pcView->GetSecondVccRail());
	AssertString("GND", pcView->GetGndRail());
	AssertString("+3V3", sBoard.GetView("IC2")->GetIntegratedCircuitView()->GetVccRail());

	pcThree = pcTranslator->GetPort("B0")->GetTrace();
	AssertNotNull(pcThree);
	AssertTrue(pcThree == pcInverter->GetPort("A0")->GetTrace());
	AssertTrue(pcInverter->GetPort("Y0")->GetTrace() == pcLatched->GetPort("A0")->GetTrace());
	pcOut = pcLatched->GetPort("B0")->GetTrace();
	AssertNotNull(pcOut);

	TestKicadSchemPassivesDriveTrace(&sBoard, pcTranslator->GetPort("A0")->GetTrace(), "HCT", 5.0f, true);
	sBoard.RunTo(100000000);
	AssertFloat(5.0f, pcTranslator->GetVCC(sBoard.pSimulation->GetTime()), 3);
	AssertFloat(3.3f, pcTranslator->GetSecondVCC(sBoard.pSimulation->GetTime()), 3);
	AssertTrue(pcTranslator->IsPowered(sBoard.pSimulation->GetTime()));
	AssertInt(TV_High, ((CLogicPort*)pcInverter->GetPort("A0"))->Read(sBoard.pSimulation->GetTimeline()).eValue);
	AssertTrue(pcThree->GetVoltage(sBoard.pSimulation->GetTime()) < 3.4f);
	AssertTrue(pcOut->GetVoltage(sBoard.pSimulation->GetTime()) < 0.6f);
	sBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemPower(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestKicadSchemPowerAndReset();
	TestKicadSchemProcessorResetDevice();
	TestKicadSchemTwoSupplies();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}
