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
#include "MicroprocessorLib/ProgrammableLogic.h"
#include "MicroprocessorLib/SDCard.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "MicroprocessorLib/LongTime.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/LTC6903View.h"
#include "LogicimLib/CircuitTest.h"
#include "LogicimLib/ComponentViewFactory.h"
#include "LogicimLib/PeripheralView.h"
#include "LogicimLib/ProgrammableLogicView.h"
#include "LogicimLib/SDCardView.h"
#include "LogicimLib/W65C816View.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/CircuitFile.h"
#include "TestLib/Assert.h"


#define CHIP_BLOCK_TEST_FILE	"Output" _FS_ "ChipBlocks.xml"
#define PERIPHERAL_TEST_FILE	"Output" _FS_ "Peripherals.xml"
#define PROGRAM_TEST_FILE		"Input" _FS_ "HEX7SEG.jed"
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
// The peripherals and programmable logic, by their elements' names: how many
// ports each has with its buses and with single pins, and how many wires.
//
//////////////////////////////////////////////////////////////////////////
struct SPeripheralViewTest
{
	const char*		szXMLName;
	size			uiBusPorts;
	size			uiWires;
	const char*		szPart;
};


static const SPeripheralViewTest gasPeripheralViewTests[] =
{
	{ "ProgrammableLogic",	18,	18,	"ATF16V8" },
	{ "LineTransceiver",	8,	8,	"MAX232E" },
	{ "RealTimeClock",		9,	19,	"BQ4802LY" },
	{ "W65C22",				14,	38,	"W65C22S" },
	{ "TL16C550",			29,	38,	"TL16C550D" },
	{ "SynchronousDRAM",	10,	30,	"AS4C32M8SA" },
	{ "SDCard",			6,	6,	"SD Card" },
};


//////////////////////////////////////////////////////////////////////////
//
// The wires of the view's ports, each on a port of its chip's if there's a
// simulation.
//
//////////////////////////////////////////////////////////////////////////
static size CountPeripheralWires(CComponentView* pcView, CViewPath* pcPath, CCircuitSimulation* pcSimulation)
{
	CPortView*	pcPortView;
	size		uiWires;
	size		i;
	size		j;

	uiWires = 0;
	for (i = 0; i < pcView->NumPortViews(); i++)
	{
		pcPortView = pcView->GetPortView(i);
		for (j = 0; j < pcPortView->NumPortNames(); j++)
		{
			if (pcSimulation != NULL)
			{
				AssertNotNull(pcPortView->GetPort(pcPath, pcSimulation, j));
			}
			uiWires++;
		}
	}
	return uiWires;
}


//////////////////////////////////////////////////////////////////////////
//
// Each can be placed, saved and loaded, has its part's levels, and has a port
// of its chip on each of its pins.
//
//////////////////////////////////////////////////////////////////////////
void TestPeripheralViews(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cSaved;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CIntegratedCircuitView*				pcView;
	SIntegratedCircuitXML				sPlaced;
	CFileUtil							cFileUtil;
	size								i;
	char								szName[] = "IC1";
	char								szFamily[] = "LVC";

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));

	cSaved.Init();
	for (i = 0; i < sizeof(gasPeripheralViewTests) / sizeof(SPeripheralViewTest); i++)
	{
		sPlaced.x = (int32)i * 100;
		sPlaced.y = 0;
		sPlaced.eRotation = ROT_East;
		sPlaced.szName = szName;
		sPlaced.szFamily = szFamily;
		sPlaced.bExplicitPowerPorts = false;
		szName[2] = (char)('1' + i);
		pcView = (CIntegratedCircuitView*)NewComponentView(gasPeripheralViewTests[i].szXMLName);
		AssertNotNull(pcView);
		AssertTrue(pcView->InitIntegratedCircuit(&sPlaced));
		cSaved.Add(pcView);
	}
	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, PERIPHERAL_TEST_FILE));
	cSaved.Kill();

	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Peripherals");
	cCircuit.Init();
	AssertTrue(LoadCircuitFile(&cCircuit, PERIPHERAL_TEST_FILE));
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);
	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	AssertSize(sizeof(gasPeripheralViewTests) / sizeof(SPeripheralViewTest), cCircuit.NumComponents());
	for (i = 0; i < cCircuit.NumComponents(); i++)
	{
		pcView = (CIntegratedCircuitView*)cCircuit.GetComponent(i);
		AssertString(gasPeripheralViewTests[i].szXMLName, pcView->GetXMLName());
		AssertString(gasPeripheralViewTests[i].szPart, pcView->GetPartType());
		AssertNotNull(cFamilies.GetPart("LVC", pcView->GetPartType()));
		AssertTrue(cFamilies.GetPart("LVC", pcView->GetPartType()) != cFamilies.Get("LVC"));
		AssertSize(gasPeripheralViewTests[i].uiBusPorts, pcView->NumPortViews());
		AssertSize(gasPeripheralViewTests[i].uiWires, CountPeripheralWires(pcView, pcPath, &pSimulation));
	}

	cCircuit.Kill();
	cPaths.Kill();
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cFamilies.Kill();
	cFileUtil.Delete(PERIPHERAL_TEST_FILE);
	ObjectsDiscard();
	ObjectsKill();
}


//////////////////////////////////////////////////////////////////////////
//
// Programmable logic is programmed from its contents, which are saved from
// the file's folder.  A test may give it others, and a real time clock a
// shorter time to its first write, but a UART nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestProgrammableLogicView(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CProgrammableLogicView*				pcLogic;
	CProgrammableLogicView*				pcEmpty;
	CPeripheralView*					pcClock;
	CPeripheralView*					pcSerial;
	CXMLWriter							cWriter;
	SCircuitTestPart					sPart;
	CChars								szReason;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Programmable Logic");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);

	pcLogic = NewMalloc<CProgrammableLogicView>();
	pcLogic->Init(0, 0, ROT_East, "IC1", "LVC", false, PROGRAM_TEST_FILE);
	cCircuit.Add(pcLogic);
	pcEmpty = NewMalloc<CProgrammableLogicView>();
	pcEmpty->Init(40, 0, ROT_East, "IC2", "LVC", false, NULL);
	cCircuit.Add(pcEmpty);
	pcClock = NewMalloc<CPeripheralView>();
	pcClock->SetPart(LBK_RealTimeClock);
	pcClock->Init(80, 0, ROT_East, "IC3", "LVC", false);
	cCircuit.Add(pcClock);
	pcSerial = NewMalloc<CPeripheralView>();
	pcSerial->SetPart(LBK_SerialInterface);
	pcSerial->Init(120, 0, ROT_East, "IC4", "LVC", false);
	cCircuit.Add(pcSerial);

	cWriter.Init();
	pcLogic->SaveXML(&cWriter);
	AssertNotNull(strstr(cWriter.GetText(), "contents=\"" PROGRAM_TEST_FILE "\""));
	cWriter.Kill();
	cWriter.Init();
	pcEmpty->SaveXML(&cWriter);
	AssertNull(strstr(cWriter.GetText(), "contents"));
	cWriter.Kill();

	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	AssertTrue(((CProgrammableLogic*)pcLogic->GetIntegratedCircuit(pcPath, &pSimulation))->IsProgrammed());
	AssertFalse(((CProgrammableLogic*)pcEmpty->GetIntegratedCircuit(pcPath, &pSimulation))->IsProgrammed());

	sPart.szPath.Init();
	sPart.szContents.Init(PROGRAM_TEST_FILE);
	sPart.iResetTime = -1;
	sPart.iDebounceTime = -1;
	szReason.Init();
	AssertTrue(pcEmpty->ChangeForTest(pcEmpty->GetIntegratedCircuit(pcPath, &pSimulation), &sPart, &szReason));
	AssertTrue(((CProgrammableLogic*)pcEmpty->GetIntegratedCircuit(pcPath, &pSimulation))->IsProgrammed());
	AssertFalse(pcClock->ChangeForTest(pcClock->GetIntegratedCircuit(pcPath, &pSimulation), &sPart, &szReason));
	AssertString("a real time clock needs a reset time and no contents", szReason.Text());
	szReason.Clear();
	sPart.szContents.Set("Input" _FS_ "PropagationTimes.csv");
	AssertFalse(pcEmpty->ChangeForTest(pcEmpty->GetIntegratedCircuit(pcPath, &pSimulation), &sPart, &szReason));
	AssertString("its contents Input" _FS_ "PropagationTimes.csv couldn't be read", szReason.Text());
	szReason.Clear();
	sPart.szContents.Clear();
	sPart.iResetTime = 1000;
	AssertTrue(pcClock->ChangeForTest(pcClock->GetIntegratedCircuit(pcPath, &pSimulation), &sPart, &szReason));
	AssertFalse(pcSerial->ChangeForTest(pcSerial->GetIntegratedCircuit(pcPath, &pSimulation), &sPart, &szReason));
	AssertString("nothing of it can be changed", szReason.Text());
	szReason.Kill();
	sPart.Kill();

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
// A socket is empty until it's given a card, its own or a test's.
//
//////////////////////////////////////////////////////////////////////////
void TestSDCardView(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CSDCardView*						apcSockets[2];
	CSDCard*							apcCards[2];
	SCircuitTestPart					sPart;
	CChars								szReason;
	uint8								auiSector[SD_CARD_SECTOR_SIZE];
	size								i;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("SD Card");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);
	for (i = 0; i < 2; i++)
	{
		apcSockets[i] = NewMalloc<CSDCardView>();
		apcSockets[i]->Init((int32)i * 40, 0, ROT_East, (i == 0) ? "IC1" : "IC2", "LVC", false, (i == 0) ? PROGRAM_TEST_FILE : NULL);
		cCircuit.Add(apcSockets[i]);
	}
	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	for (i = 0; i < 2; i++)
	{
		apcCards[i] = (CSDCard*)apcSockets[i]->GetIntegratedCircuit(pcPath, &pSimulation);
	}
	AssertTrue(apcCards[0]->HasCard());
	AssertFalse(apcCards[1]->HasCard());

	sPart.szPath.Init();
	sPart.szContents.Init("Input" _FS_ "PropagationTimes.csv");
	sPart.iResetTime = -1;
	sPart.iDebounceTime = -1;
	szReason.Init();
	AssertTrue(apcSockets[1]->ChangeForTest(apcCards[1], &sPart, &szReason));
	AssertTrue(apcCards[1]->HasCard());
	apcCards[1]->GetSector(0, auiSector);
	AssertInt(0, memcmp("\"Family\"", auiSector, 8));
	sPart.szContents.Set("Input" _FS_ "NoSuchCard.bin");
	AssertFalse(apcSockets[1]->ChangeForTest(apcCards[1], &sPart, &szReason));
	AssertString("its contents Input" _FS_ "NoSuchCard.bin couldn't be read", szReason.Text());
	szReason.Kill();
	sPart.Kill();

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
	TestPeripheralViews();
	TestProgrammableLogicView();
	TestSDCardView();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

