#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/ClockOscillator.h"
#include "MicroprocessorLib/PowerSource.h"
#include "MicroprocessorLib/LTC6903.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "MicroprocessorLib/LongTime.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/LTC6903View.h"
#include "LogicimLib/W65C816View.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/CircuitFile.h"
#include "TestLib/Assert.h"


#define CHIP_BLOCK_TEST_FILE	"Output" _FS_ "ChipBlocks.xml"
#define W65C816_TEST_LAYOUT		"PHI2=L0,Data 7=L20,Data 0=L34,RWB=R4,Address 15=R12,Address 0=R42,MX=R48"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CW65C816View* NewW65C816TestView(int iPinSpacing, bool bSinglePins, const char* szPinLayout)
{
	CW65C816View*		pcMPU;
	SLogicBlockLayout	sLayout;

	sLayout.Init();
	sLayout.iPinSpacing = iPinSpacing;
	sLayout.bSinglePins = bSinglePins;
	sLayout.szPinLayout = szPinLayout;
	pcMPU = NewMalloc<CW65C816View>();
	pcMPU->Init(0, 0, ROT_East, "IC1", "LVC", false, &sLayout);
	return pcMPU;
}


//////////////////////////////////////////////////////////////////////////
//
// A W65C816 without a layout is drawn as Logicim's is.  With one its pins
// are where that has them, and it can have one for each bit of its buses.
//
//////////////////////////////////////////////////////////////////////////
void TestW65C816ViewLayouts(void)
{
	CW65C816View*	pcMPU;
	int32			iFirst;

	pcMPU = NewMalloc<CW65C816View>();
	pcMPU->Init(0, 0, ROT_East, "IC1", "LVC", false);
	AssertSize(16, pcMPU->NumPortViews());
	AssertSize(16, pcMPU->GetPortView("Address 0")->NumPortNames());
	AssertInt(-6, pcMPU->GetPortView("PHI2")->GetGridPosition().y);
	AssertInt(-8, pcMPU->GetPortView("RWB")->GetGridPosition().y);
	AssertFalse(pcMPU->HasSinglePins());
	SafeKill(pcMPU);

	pcMPU = NewW65C816TestView(2, true, W65C816_TEST_LAYOUT);
	AssertSize(7 + 4 + 16 + 3 + 8, pcMPU->NumPortViews());
	AssertTrue(pcMPU->HasSinglePins());
	iFirst = pcMPU->GetPortView("PHI2")->GetGridPosition().y;
	AssertInt(iFirst + 20, pcMPU->GetPortView("Data 7")->GetGridPosition().y);
	AssertInt(iFirst + 34, pcMPU->GetPortView("Data 0")->GetGridPosition().y);
	AssertInt(iFirst + 4, pcMPU->GetPortView("RWB")->GetGridPosition().y);
	AssertInt(iFirst + 12, pcMPU->GetPortView("Address 15")->GetGridPosition().y);
	AssertInt(iFirst + 42, pcMPU->GetPortView("Address 0")->GetGridPosition().y);
	AssertTrue(pcMPU->GetPortView("Data 7")->GetGridPosition().x < 0);
	AssertTrue(pcMPU->GetPortView("Address 15")->GetGridPosition().x > 0);
	AssertTrue(pcMPU->GetPortView("RESB")->IsInverting());
	SafeKill(pcMPU);

	//Its buses are each one port with a layout too.
	pcMPU = NewW65C816TestView(2, false, "PHI2=L0,Data =L20,Address =R12");
	AssertSize(16, pcMPU->NumPortViews());
	AssertSize(8, pcMPU->GetPortView("Data 0")->NumPortNames());
	AssertTrue(pcMPU->GetPortView("Data 0")->GetGridPosition().x < 0);
	SafeKill(pcMPU);
}


//////////////////////////////////////////////////////////////////////////
//
// A chip is saved with its layout only if it isn't as one is placed.
//
//////////////////////////////////////////////////////////////////////////
void TestChipBlockViewFile(void)
{
	CCircuitView	cSaved;
	CCircuitView	cLoaded;
	CW65C816View*	pcMPU;
	CLTC6903View*	pcOscillator;
	CClockView*		pcClock;
	CTextFile		cFile;
	CFileUtil		cFileUtil;

	cFileUtil.MakeDir("Output");
	cSaved.Init();
	cSaved.Add(NewW65C816TestView(2, true, W65C816_TEST_LAYOUT));
	pcMPU = NewMalloc<CW65C816View>();
	pcMPU->Init(60, 0, ROT_East, "IC2", "LVC", false);
	cSaved.Add(pcMPU);
	pcOscillator = NewMalloc<CLTC6903View>();
	pcOscillator->Init(120, 0, ROT_East, "IC3", "LVC", false);
	cSaved.Add(pcOscillator);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init(160, 0, ROT_East, "Y1", "LVC", false, 1843200, false, true);
	cSaved.Add(pcClock);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init(180, 0, ROT_East, "Y2", "LVC", false, 25000000, true);
	cSaved.Add(pcClock);
	AssertTrue(SaveCircuitFile(&cSaved, CHIP_BLOCK_TEST_FILE));

	cFile.Init();
	AssertTrue(cFile.Read(CHIP_BLOCK_TEST_FILE));
	AssertTrue(strstr(cFile.Text(), "<W65C816 name=\"IC1\" x=\"0\" y=\"0\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" pinSpacing=\"2\" singlePins=\"true\" pinLayout=\"" W65C816_TEST_LAYOUT "\"/>") != NULL);
	AssertTrue(strstr(cFile.Text(), "<W65C816 name=\"IC2\" x=\"60\" y=\"0\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\"/>") != NULL);
	AssertTrue(strstr(cFile.Text(), "<LTC6903 name=\"IC3\" x=\"120\" y=\"0\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\"/>") != NULL);
	AssertTrue(strstr(cFile.Text(), "inverseOut=\"false\" enable=\"true\"/>") != NULL);
	AssertTrue(strstr(cFile.Text(), "inverseOut=\"true\"/>") != NULL);
	cFile.Kill();

	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, CHIP_BLOCK_TEST_FILE));
	AssertSize(5, cLoaded.NumComponents());
	pcMPU = (CW65C816View*)cLoaded.GetComponent(0);
	AssertTrue(pcMPU->HasSinglePins());
	AssertSize(38, pcMPU->NumPortViews());
	AssertInt(20, pcMPU->GetPortView("Data 7")->GetGridPosition().y - pcMPU->GetPortView("PHI2")->GetGridPosition().y);
	pcMPU = (CW65C816View*)cLoaded.GetComponent(1);
	AssertFalse(pcMPU->HasSinglePins());
	AssertSize(16, pcMPU->NumPortViews());
	AssertSize(6, cLoaded.GetComponent(2)->NumPortViews());
	AssertTrue(((CClockView*)cLoaded.GetComponent(3))->HasEnable());
	AssertNotNull(cLoaded.GetComponent(3)->GetPortView("Enable"));
	AssertFalse(((CClockView*)cLoaded.GetComponent(4))->HasEnable());
	AssertNull(cLoaded.GetComponent(4)->GetPortView("Enable"));
	cLoaded.Kill();
	cSaved.Kill();
	cFileUtil.Delete(CHIP_BLOCK_TEST_FILE);
}


//////////////////////////////////////////////////////////////////////////
//
// The value of the port's trace.
//
//////////////////////////////////////////////////////////////////////////
static ETraceValue GetChipBlockTestValue(CFamilyVoltageConfiguration* pcFamily, CComponentView* pcView, const char* szPort, CViewPath* pcPath, CCircuitSimulation* pcSimulation)
{
	CTrace*	pcTrace;

	pcTrace = pcView->GetPortView(szPort)->GetPort(pcPath, pcSimulation, 0)->GetTrace();
	return pcFamily->GetValue(pcTrace->GetVoltage(pcSimulation->GetTime()), pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL)->GetVcc());
}


//////////////////////////////////////////////////////////////////////////
//
// Simulated, a 74LVC1GX04's X2 is X1 inverted and its Y is X1, a clock's
// enable is its oscillator's, and an LTC6903 is its chip.
//
//////////////////////////////////////////////////////////////////////////
void TestChipBlockViewSimulation(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	CFamilyVoltageConfiguration*		pcFamily;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CLogic74PackageView*				pcDriver;
	CLTC6903View*						pcOscillator;
	CClockView*							pcClock;
	CPowerSource*						pcSupply;
	const char*							aszPorts[] = { "X1", "Y", "~{X2}" };
	SInt32Vec2							sPosition;
	size								i;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pcFamily = cFamilies.Get("LVC");
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Chip Blocks");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);

	pcDriver = NewMalloc<CLogic74PackageView>();
	pcDriver->Init(0, 0, ROT_East, "IC1", "LVC", false, "1GX04");
	cCircuit.Add(pcDriver);
	AssertSize(3, pcDriver->NumPortViews());
	AssertTrue(pcDriver->GetPortView("Y1")->IsInverting());
	for (i = 0; i < 3; i++)
	{
		sPosition = pcDriver->GetPortView((i == 0) ? "A" : ((i == 1) ? "Y0" : "Y1"))->GetGridPosition();
		cCircuit.AddTrace(sPosition.x, sPosition.y, sPosition.x + ((i == 0) ? -4 : 4), sPosition.y);
		AssertString(aszPorts[i], pcDriver->GetPortView((i == 0) ? "A" : ((i == 1) ? "Y0" : "Y1"))->GetText());
	}
	pcOscillator = NewMalloc<CLTC6903View>();
	pcOscillator->Init(40, 0, ROT_East, "IC2", "LVC", false);
	cCircuit.Add(pcOscillator);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init(80, 0, ROT_East, "Y1", "LVC", false, 1000000, false, true);
	cCircuit.Add(pcClock);

	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	AssertTrue(((CLTC6903*)pcOscillator->GetIntegratedCircuit(pcPath, &pSimulation))->IsRunning());
	AssertFloat(1039.0f, (float32)((CLTC6903*)pcOscillator->GetIntegratedCircuit(pcPath, &pSimulation))->GetFrequency(), 0);
	AssertNotNull(pcClock->GetPortView("Enable")->GetPort(pcPath, &pSimulation, 0));

	pcSupply = &OTMalloc<CPowerSource>(pSimulation->GetSubcircuitTopSimulation(), "Supply", pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL)->GetVcc());
	AssertTrue(pcSupply->GetPowerOutPort()->ConnectLive(pcDriver->GetPortView("A")->GetPort(pcPath, &pSimulation, 0)->GetTrace(), pSimulation->GetTimeline()));
	pSimulation->GetTimeline()->RunToTime(NanosecondsToTime(50.0));
	AssertInt(TV_High, GetChipBlockTestValue(pcFamily, pcDriver, "Y0", pcPath, &pSimulation));
	AssertInt(TV_Low, GetChipBlockTestValue(pcFamily, pcDriver, "Y1", pcPath, &pSimulation));

	cCircuit.Kill();
	cPaths.Kill();
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cFamilies.Kill();
	ObjectsDiscard();
	ObjectsKill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestChipBlockView(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestW65C816ViewLayouts();
	TestChipBlockViewFile();
	TestChipBlockViewSimulation();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

