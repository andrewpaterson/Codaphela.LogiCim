#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/PowerSource.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/AndGateView.h"
#include "LogicimLib/ComponentViewFactory.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/CircuitColours.h"
#include "TestLib/Assert.h"
#include "TestLogicimRender.h"


Ptr<CCircuitFonts> LoadTestCircuitFonts(void);
void KillTestCircuitFonts(CCircuitFonts* pcFonts);
void AssertGridPosition(int32 x, int32 y, CPortView* pcPortView);


//A part with buses: the first port of a bus a side, and how many ports it has with its buses and with single pins.
struct SLogic74TestBusPart
{
	const char*		szPartType;
	const char*		szLeft;
	const char*		szRight;
	size			uiBusPorts;
	size			uiSinglePorts;
};


//////////////////////////////////////////////////////////////////////////
//
// The part whole, at the origin, with nothing set.
//
//////////////////////////////////////////////////////////////////////////
static CLogic74PackageView* NewLogic74TestPackage(const char* szPartType)
{
	CLogic74PackageView*	pcPackage;

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", "LVC", false, szPartType);
	return pcPackage;
}


//////////////////////////////////////////////////////////////////////////
//
// The part whole at (x, 0) with its pins two grid units apart, as a KiCad
// import's are, laid out as szPinLayout has them if it isn't NULL.
//
//////////////////////////////////////////////////////////////////////////
static CLogic74PackageView* NewLogic74SpacedPackage(int32 x, const char* szPartType, const char* szPinLayout, bool bSinglePins)
{
	CLogic74PackageView*	pcPackage;
	SLogicBlockLayout	sLayout;

	sLayout.iPinSpacing = 2;
	sLayout.szPinLayout = szPinLayout;
	sLayout.bSinglePins = bSinglePins;
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(x, 0, ROT_East, "U1", "LVC", false, szPartType, &sLayout);
	return pcPackage;
}


//////////////////////////////////////////////////////////////////////////
//
// Part types are found by their row, a small logic part by the type after
// its G with the count before it.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74Parts(void)
{
	SLogic74PartType	sType;
	CChars				sz;

	AssertTrue(FindLogic74Part(&sType, "00"));
	AssertString("00", sType.psPart->szPartType);
	AssertInt(GF_Nand, sType.psPart->eGateFunction);
	AssertInt(4, sType.iUnitCount);
	AssertInt(2, sType.psPart->iInputCount);
	sz.Init();
	GetLogic74Description(&sz, &sType);
	AssertString("Quad 2-Input NAND", sz.Text());
	sz.Kill();

	AssertTrue(FindLogic74Part(&sType, "2G04"));
	AssertString("04", sType.psPart->szPartType);
	AssertInt(2, sType.iUnitCount);
	sz.Init();
	GetLogic74Description(&sz, &sType);
	AssertString("Dual Inverter", sz.Text());
	sz.Kill();

	AssertTrue(FindLogic74Part(&sType, "1G332"));
	AssertInt(GF_Or, sType.psPart->eGateFunction);
	AssertInt(1, sType.iUnitCount);
	AssertInt(3, sType.psPart->iInputCount);

	AssertTrue(FindLogic74Part(&sType, "14"));
	sz.Init();
	GetLogic74Description(&sz, &sType);
	AssertString("Hex Schmitt Inverter", sz.Text());
	sz.Kill();

	AssertFalse(FindLogic74Part(&sType, "9999"));
	AssertNull(sType.psPart);
	AssertFalse(FindLogic74Part(&sType, ""));
	AssertFalse(FindLogic74Part(&sType, NULL));

	sz.Init();
	GetLogic74PartNumber(&sz, "HCT", "00");
	AssertString("74HCT00", sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A quad NAND's gates are four grid units apart in a box, their inputs out
// at -5 and their outputs out at 6.  An inverter part's are two apart.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74PackageViewGeometry(void)
{
	CLogic74PackageView*	pcPackage;
	CChars					sz;
	SFloat64Bounds			sBox;

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U5", "LVC", false, "00");
	AssertString("74 Series Package", pcPackage->GetType());
	AssertString("Logic74Package", pcPackage->GetXMLName());
	sz.Init();
	pcPackage->GetDescription(&sz);
	AssertString("Quad 2-Input NAND", sz.Text());
	sz.Kill();
	sz.Init();
	pcPackage->GetPartNumber(&sz);
	AssertString("74LVC00", sz.Text());
	sz.Kill();
	AssertInt(4, pcPackage->GetUnitCount());
	AssertSize(12, pcPackage->NumPortViews());
	AssertGridPosition(-5, -7, pcPackage->GetPortView("1A"));
	AssertGridPosition(-5, -5, pcPackage->GetPortView("1B"));
	AssertGridPosition(6, -6, pcPackage->GetPortView("1Y"));
	AssertGridPosition(-5, 7, pcPackage->GetPortView("4B"));
	AssertGridPosition(6, 6, pcPackage->GetPortView("4Y"));
	AssertNull(pcPackage->GetPortView("5A"));
	AssertTrue(pcPackage->GetLocalBounds(&sBox));
	AssertDouble(-5, sBox.sMinimum.x, 6);
	AssertDouble(-10, sBox.sMinimum.y, 6);
	AssertDouble(6, sBox.sMaximum.x, 6);
	AssertDouble(10, sBox.sMaximum.y, 6);
	SafeKill(pcPackage);

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U6", "LVC", false, "04");
	AssertSize(12, pcPackage->NumPortViews());
	AssertGridPosition(-5, -5, pcPackage->GetPortView("1A"));
	AssertGridPosition(6, -5, pcPackage->GetPortView("1Y"));
	AssertGridPosition(-5, 5, pcPackage->GetPortView("6A"));
	AssertTrue(pcPackage->GetLocalBounds(&sBox));
	AssertDouble(-8, sBox.sMinimum.y, 6);
	AssertDouble(8, sBox.sMaximum.y, 6);
	SafeKill(pcPackage);

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U7", "LVC", false, "86");
	AssertGridPosition(-5, -7, pcPackage->GetPortView("1A"));
	AssertGridPosition(6, 6, pcPackage->GetPortView("4Y"));
	SafeKill(pcPackage);

	//A part with no row is an empty box.
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U8", "LVC", false, "9999");
	AssertNull(pcPackage->GetPart());
	AssertSize(0, pcPackage->NumPortViews());
	SafeKill(pcPackage);
}


//////////////////////////////////////////////////////////////////////////
//
// A unit is drawn and ported as the generic gate is, and goes on to the
// part's next unit until its last.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74UnitViewGeometry(void)
{
	CLogic74UnitView*	pcUnit;
	CComponentView*		pcNext;
	int					i;

	pcUnit = NewMalloc<CLogic74UnitView>();
	pcUnit->Init(10, 4, ROT_East, "U5", "LVC", false, "00", 2);
	AssertString("74 Series Unit", pcUnit->GetType());
	AssertString("Logic74Unit", pcUnit->GetXMLName());
	AssertInt(2, pcUnit->GetUnit());
	AssertChar('C', pcUnit->GetUnitLetter());
	AssertString("00", pcUnit->GetPartType());
	AssertInt(4, pcUnit->GetUnitCount());
	AssertSize(3, pcUnit->NumPortViews());
	AssertGridPosition(9, 3, pcUnit->GetPortView("Input 0"));
	AssertGridPosition(9, 5, pcUnit->GetPortView("Input 1"));
	AssertGridPosition(13, 4, pcUnit->GetPortView("Output"));
	AssertTrue(pcUnit->GetPortView("Output")->IsInverting());

	pcNext = pcUnit->NewNextUnit();
	AssertNotNull(pcNext);
	AssertChar('D', ((CLogic74UnitView*)pcNext)->GetUnitLetter());
	AssertString("U5", pcNext->GetName());
	AssertNull(pcNext->NewNextUnit());
	SafeKill(pcNext);
	SafeKill(pcUnit);

	//An inverter unit is a triangle with a bubble.
	pcUnit = NewMalloc<CLogic74UnitView>();
	pcUnit->Init(10, 4, ROT_East, "U6", "LVC", false, "04", 0);
	AssertSize(2, pcUnit->NumPortViews());
	AssertGridPosition(9, 4, pcUnit->GetPortView("Input"));
	AssertGridPosition(12, 4, pcUnit->GetPortView("Output"));
	AssertTrue(pcUnit->GetPortView("Output")->IsInverting());
	AssertInt(6, pcUnit->GetUnitCount());
	for (i = 0; i < 5; i++)
	{
		pcNext = pcUnit->NewNextUnit();
		AssertNotNull(pcNext);
		SafeKill(pcUnit);
		pcUnit = (CLogic74UnitView*)pcNext;
	}
	AssertChar('F', pcUnit->GetUnitLetter());
	AssertNull(pcUnit->NewNextUnit());
	SafeKill(pcUnit);

	//An exclusive OR's inputs are a grid unit further back.
	pcUnit = NewMalloc<CLogic74UnitView>();
	pcUnit->Init(0, 0, ROT_East, "U7", "LVC", false, "2G86", 1);
	AssertInt(2, pcUnit->GetUnitCount());
	AssertGridPosition(-2, -1, pcUnit->GetPortView("Input 0"));
	AssertGridPosition(2, 0, pcUnit->GetPortView("Output"));
	AssertFalse(pcUnit->GetPortView("Output")->IsInverting());
	SafeKill(pcUnit);
}


//////////////////////////////////////////////////////////////////////////
//
// A package and its units placed apart, saved and loaded back.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74ViewsFile(void)
{
	CCircuitView			cSaved;
	CCircuitView			cLoaded;
	CLogic74PackageView*	pcPackage;
	CLogic74UnitView*		pcUnit;
	CFileUtil				cFileUtil;
	int						i;

	cSaved.Init();
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_West, "U5", "HCT", false, "14");
	cSaved.Add(pcPackage);
	for (i = 0; i < 4; i++)
	{
		pcUnit = NewMalloc<CLogic74UnitView>();
		pcUnit->Init(20, 6 * i, ROT_East, "U6", "LVC", false, "08", i);
		cSaved.Add(pcUnit);
	}

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Logic74Parts.xml"));
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74Parts.xml"));
	AssertSize(5, cLoaded.NumComponents());

	pcPackage = (CLogic74PackageView*)cLoaded.GetComponent(0);
	AssertString("74 Series Package", pcPackage->GetType());
	AssertString("14", pcPackage->GetPartType());
	AssertString("HCT", pcPackage->GetFamily());
	AssertInt(6, pcPackage->GetUnitCount());
	AssertInt(ROT_West, pcPackage->GetRotation());
	AssertString("U5", pcPackage->GetName());
	for (i = 0; i < 4; i++)
	{
		pcUnit = (CLogic74UnitView*)cLoaded.GetComponent(1 + i);
		AssertString("74 Series Unit", pcUnit->GetType());
		AssertInt(i, pcUnit->GetUnit());
		AssertString("08", pcUnit->GetPartType());
		AssertInt(6 * i, pcUnit->GetPosition().y);
	}
	cLoaded.Kill();
	cSaved.Kill();
	cFileUtil.Delete("Output" _FS_ "Logic74Parts.xml");
}


//////////////////////////////////////////////////////////////////////////
//
// Each of a quad NAND's gates follows its own inputs: a supply on 2A and
// 2B drives 2Y low and leaves the others' outputs as they were.  A NAND
// unit with one input high and the other unwired drives nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74ViewsSimulation(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	CFamilyVoltageConfiguration*		pcFamily;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CLogic74PackageView*				pcPackage;
	CLogic74UnitView*					pcUnit;
	CTraceView*							pcIn;
	CTraceView*							pcOut;
	CTraceView*							pcOther;
	CTraceView*							pcUnitOut;
	CPowerSource*						pcSupply;
	float32								fVcc;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pcFamily = cFamilies.Get("LVC");
	fVcc = pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL)->GetVcc();
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Logic 74 Parts");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);

	//2A at (-5, -3) and 2B at (-5, -1) both on the input trace.
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U5", "LVC", false, "00");
	cCircuit.Add(pcPackage);
	pcIn = cCircuit.AddTrace(-10, -3, -5, -3);
	cCircuit.AddTrace(-8, -3, -8, -1);
	cCircuit.AddTrace(-8, -1, -5, -1);
	pcOut = cCircuit.AddTrace(6, -2, 10, -2);
	pcOther = cCircuit.AddTrace(6, 2, 10, 2);

	pcUnit = NewMalloc<CLogic74UnitView>();
	pcUnit->Init(20, 0, ROT_East, "U6", "LVC", false, "00", 0);
	cCircuit.Add(pcUnit);
	cCircuit.AddTrace(-10, -3, -10, -12);
	cCircuit.AddTrace(-10, -12, 15, -12);
	cCircuit.AddTrace(15, -12, 15, -1);
	cCircuit.AddTrace(15, -1, 19, -1);
	pcUnitOut = cCircuit.AddTrace(23, 0, 26, 0);

	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	AssertTrue(pcPackage->GetPortView("2A")->GetPort(pcPath, &pSimulation, 0)->GetTrace() == pcIn->GetTrace(pcPath, &pSimulation, 0));
	AssertTrue(pcPackage->GetPortView("2B")->GetPort(pcPath, &pSimulation, 0)->GetTrace() == pcIn->GetTrace(pcPath, &pSimulation, 0));
	AssertTrue(pcPackage->GetPortView("2Y")->GetPort(pcPath, &pSimulation, 0)->GetTrace() == pcOut->GetTrace(pcPath, &pSimulation, 0));
	AssertTrue(pcUnit->GetPortView("Input 0")->GetPort(pcPath, &pSimulation, 0)->GetTrace() == pcIn->GetTrace(pcPath, &pSimulation, 0));

	pcSupply = &OTMalloc<CPowerSource>(pSimulation->GetSubcircuitTopSimulation(), "Supply", fVcc);
	AssertTrue(pcSupply->GetPowerOutPort()->ConnectLive(pcIn->GetTrace(pcPath, &pSimulation, 0), pSimulation->GetTimeline()));
	pSimulation->GetTimeline()->Run();
	AssertInt(TV_High, pcFamily->GetValue(pcIn->GetTrace(pcPath, &pSimulation, 0)->GetVoltage(pSimulation->GetTime()), fVcc));
	AssertInt(TV_Low, pcFamily->GetValue(pcOut->GetTrace(pcPath, &pSimulation, 0)->GetVoltage(pSimulation->GetTime()), fVcc));
	AssertTrue(pcFamily->GetValue(pcOther->GetTrace(pcPath, &pSimulation, 0)->GetVoltage(pSimulation->GetTime()), fVcc) != TV_Low);
	AssertTrue(pcFamily->GetValue(pcUnitOut->GetTrace(pcPath, &pSimulation, 0)->GetVoltage(pSimulation->GetTime()), fVcc) != TV_Low);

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
// Gate parts as blocks, and a NAND part's and an inverter part's units
// placed apart.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74ViewsRender(void)
{
	CCircuitView			cCircuit;
	CCircuitColours			cColours;
	Ptr<CCircuitFonts>		pFonts;
	CLogic74PackageView*	pcPackage;
	CLogic74UnitView*		pcUnit;
	int						i;
	const char*				aszPackages[] = { "00", "04", "86", "11", "20" };

	ObjectsInit();
	pFonts = LoadTestCircuitFonts();
	cColours.InitLogicim();
	cCircuit.Init();

	for (i = 0; i < 5; i++)
	{
		pcPackage = NewMalloc<CLogic74PackageView>();
		pcPackage->Init(-26 + 13 * i, -5, ROT_East, "U5", "LVC", false, aszPackages[i]);
		cCircuit.Add(pcPackage);
	}
	for (i = 0; i < 4; i++)
	{
		pcUnit = NewMalloc<CLogic74UnitView>();
		pcUnit->Init(-24 + 7 * i, 12, ROT_East, "U6", "LVC", false, "00", i);
		cCircuit.Add(pcUnit);
	}
	for (i = 0; i < 4; i++)
	{
		pcUnit = NewMalloc<CLogic74UnitView>();
		pcUnit->Init(6 + 7 * i, 12, ROT_East, "U7", "LVC", false, i < 2 ? "32" : "02", i);
		cCircuit.Add(pcUnit);
	}
	AssertRenderedCircuit(&cCircuit, &cColours, 1440, 720, 2, NULL, NULL, true, "Logic74Parts", &pFonts);

	cCircuit.Kill();
	KillTestCircuitFonts(&pFonts);
	pFonts = NULL;
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// The generic blocks at their placed sizes, and the real parts made from
// them, labelled as their parts are.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74BlocksRender(void)
{
	CCircuitView			cCircuit;
	CCircuitColours			cColours;
	Ptr<CCircuitFonts>		pFonts;
	CLogicBlockView*		pcBlock;
	CLogic74PackageView*	pcPackage;
	CLogic74UnitView*		pcUnit;
	SLogicBlockParams		sParams;
	int						i;
	const char*				aszBlocks[] = { "Register", "Latch", "BusBuffer", "BusTransceiver", "Multiplexer", "Decoder", "Adder", "Comparator" };
	const char*				aszPackages[] = { "574", "16373", "244", "541", "125", "245", "157", "3253", "138", "283", "521", "161", "74" };
	ELogicBlockKind			eKind;

	ObjectsInit();
	pFonts = LoadTestCircuitFonts();
	cColours.InitLogicim();
	cCircuit.Init();

	for (i = 0; i < 8; i++)
	{
		AssertTrue(CLogicBlockView::FindKind(aszBlocks[i], &eKind));
		CLogicBlockView::GetDefaultParams(eKind, &sParams);
		pcBlock = (CLogicBlockView*)NewComponentView(aszBlocks[i]);
		pcBlock->Init(-60 + 15 * i, -36, ROT_East, "U1", "LVC", false, eKind, &sParams);
		AssertString(aszBlocks[i], pcBlock->GetXMLName());
		cCircuit.Add(pcBlock);
	}
	for (i = 0; i < 13; i++)
	{
		pcPackage = NewMalloc<CLogic74PackageView>();
		pcPackage->Init(-60 + 15 * (i % 9), -2 + 36 * (i / 9), ROT_East, "U2", "LVC", false, aszPackages[i]);
		AssertNotNull(pcPackage->GetPart());
		cCircuit.Add(pcPackage);
	}
	for (i = 0; i < 2; i++)
	{
		pcUnit = NewMalloc<CLogic74UnitView>();
		pcUnit->Init(5 + 10 * i, 34, ROT_East, "U3", "LVC", false, "74", i);
		cCircuit.Add(pcUnit);
	}
	AssertRenderedCircuit(&cCircuit, &cColours, 2800, 2200, 2, NULL, NULL, true, "Logic74Blocks", &pFonts);

	cCircuit.Kill();
	KillTestCircuitFonts(&pFonts);
	pFonts = NULL;
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC273 is a register whose active low master reset is where a
// 74LVC574's output enable is.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74ResetRegister(void)
{
	CLogic74PackageView*	pcPackage;
	CChars					sz;

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", "LVC", false, "273");
	sz.Init();
	pcPackage->GetPartNumber(&sz);
	AssertString("74LVC273", sz.Text());
	sz.Kill();
	sz.Init();
	pcPackage->GetDescription(&sz);
	AssertString("Octal Reset Register", sz.Text());
	sz.Kill();
	AssertSize(4, pcPackage->NumPortViews());
	AssertNotNull(pcPackage->GetPortView("MR"));
	AssertTrue(pcPackage->GetPortView("MR")->IsInverting());
	AssertTrue(pcPackage->GetPortViewByLabel("MR", true) == pcPackage->GetPortView("MR"));
	AssertNull(pcPackage->GetPortView("OE"));
	SafeKill(pcPackage);
}


//////////////////////////////////////////////////////////////////////////
//
// The 273's data and outputs are each one port of 8 bits.
//
//////////////////////////////////////////////////////////////////////////
static void AssertLogic74Buses(CLogic74PackageView* pcPackage)
{
	AssertFalse(pcPackage->HasSinglePins());
	AssertSize(4, pcPackage->NumPortViews());
	AssertSize(8, pcPackage->GetPortView("D0")->NumPortNames());
	AssertString("D7", pcPackage->GetPortView("D0")->GetPortName(7));
	AssertString("D", pcPackage->GetPortView("D0")->GetText());
	AssertTrue(pcPackage->GetPortView("D7") == pcPackage->GetPortView("D0"));
	AssertSize(8, pcPackage->GetPortView("Q0")->NumPortNames());
	AssertString("Q", pcPackage->GetPortView("Q0")->GetText());
	AssertSize(1, pcPackage->GetPortView("CP")->NumPortNames());
	AssertSize(1, pcPackage->GetPortView("MR")->NumPortNames());
}


//////////////////////////////////////////////////////////////////////////
//
// The 273 has a port for each bit.
//
//////////////////////////////////////////////////////////////////////////
static void AssertLogic74SinglePins(CLogic74PackageView* pcPackage)
{
	AssertTrue(pcPackage->HasSinglePins());
	AssertSize(18, pcPackage->NumPortViews());
	AssertSize(1, pcPackage->GetPortView("D0")->NumPortNames());
	AssertTrue(pcPackage->GetPortView("D7") != pcPackage->GetPortView("D0"));
}


//////////////////////////////////////////////////////////////////////////
//
// A 273 has buses unless it's asked for single pins, by its property too,
// and either is kept when it's saved.  One saved before it had buses has
// single pins.  A part that hasn't buses has no such property.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74Buses(void)
{
	CCircuitView						cSaved;
	CCircuitView						cLoaded;
	CLogic74PackageView*				pcPackage;
	CLogic74PackageView*				pcChanged;
	CComponentProperties				cProperties;
	SComponentPropertiesContext			sContext;
	CFileUtil							cFileUtil;
	CTextFile							cTextFile;
	CChars								szBefore;
	CFamilyVoltageConfigurationStore	cFamilies;

	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	memset(&sContext, 0, sizeof(SComponentPropertiesContext));
	sContext.pcFamilies = &cFamilies;
	cSaved.Init();
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", "LVC", false, "273");
	AssertLogic74Buses(pcPackage);
	cSaved.Add(pcPackage);

	cProperties.Init();
	pcPackage->GetProperties(&cProperties, &sContext);
	AssertFalse(cProperties.GetBoolean("singlePins", true));
	AssertTrue(cProperties.SetValue("singlePins", "true"));
	pcChanged = NewMalloc<CLogic74PackageView>();
	AssertTrue(pcChanged->InitFromProperties(40, 0, ROT_East, &cProperties, &sContext));
	AssertLogic74SinglePins(pcChanged);
	cSaved.Add(pcChanged);
	cProperties.Kill();

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Logic74Buses.xml"));
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74Buses.xml"));
	AssertSize(2, cLoaded.NumComponents());
	AssertLogic74Buses((CLogic74PackageView*)cLoaded.GetComponent(0));
	AssertLogic74SinglePins((CLogic74PackageView*)cLoaded.GetComponent(1));
	cLoaded.Kill();
	cSaved.Kill();

	cTextFile.Init();
	AssertTrue(cTextFile.Read("Output" _FS_ "Logic74Buses.xml"));
	szBefore.Init(cTextFile.Text());
	AssertSize(1, szBefore.Occurrences(" singlePins=\"false\""));
	AssertSize(0, szBefore.Occurrences(" singlePins=\"true\""));
	szBefore.Replace(" singlePins=\"false\"", "");
	cTextFile.Kill();
	cTextFile.Init(szBefore.Text());
	AssertTrue(cTextFile.Write("Output" _FS_ "Logic74Buses.xml"));
	cTextFile.Kill();
	szBefore.Kill();
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74Buses.xml"));
	AssertLogic74SinglePins((CLogic74PackageView*)cLoaded.GetComponent(0));
	cLoaded.Kill();
	cFileUtil.Delete("Output" _FS_ "Logic74Buses.xml");

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U2", "LVC", false, "244");
	AssertFalse(pcPackage->HasSinglePins());
	AssertSize(18, pcPackage->NumPortViews());
	cProperties.Init();
	pcPackage->GetProperties(&cProperties, &sContext);
	AssertFalse(cProperties.SetValue("singlePins", "true"));
	cProperties.Kill();
	SafeKill(pcPackage);
	cFamilies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every bus chip's sides are 8 bit ports, two a side for a 16 bit part, and a
// pin a bit with single pins: the same ports of the chip either way.  An
// inverting buffer's output bus has its bubble and overline.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74BusParts(void)
{
	SLogic74TestBusPart		asParts[] =
	{
		{ "273", "D0", "Q0", 4, 18 },		{ "373", "D0", "Q0", 4, 18 },		{ "374", "D0", "Q0", 4, 18 },
		{ "573", "D0", "Q0", 4, 18 },		{ "574", "D0", "Q0", 4, 18 },		{ "540", "A0", "Y0", 4, 18 },
		{ "541", "A0", "Y0", 4, 18 },		{ "245", "A0", "B0", 4, 18 },		{ "4245", "A0", "B0", 4, 18 },
		{ "543", "A0", "B0", 8, 22 },		{ "16373", "2D0", "2Q0", 8, 36 },	{ "16374", "1D0", "1Q0", 8, 36 },
		{ "164245", "2A0", "2B0", 8, 36 },
	};
	CLogic74PackageView*	pcBuses;
	CLogic74PackageView*	pcPins;
	size					i;
	size					j;
	size					k;

	for (i = 0; i < sizeof(asParts) / sizeof(SLogic74TestBusPart); i++)
	{
		pcBuses = NewLogic74TestPackage(asParts[i].szPartType);
		AssertFalse(pcBuses->HasSinglePins());
		AssertSize(asParts[i].uiBusPorts, pcBuses->NumPortViews());
		AssertSize(8, pcBuses->GetPortView(asParts[i].szLeft)->NumPortNames());
		AssertSize(8, pcBuses->GetPortView(asParts[i].szRight)->NumPortNames());
		pcPins = NewLogic74SpacedPackage(0, asParts[i].szPartType, NULL, true);
		AssertTrue(pcPins->HasSinglePins());
		AssertSize(asParts[i].uiSinglePorts, pcPins->NumPortViews());
		//noinspection DuplicatedCode: loops over ports and their names, each with asserts of its own.
		for (j = 0; j < pcBuses->NumPortViews(); j++)
		{
			for (k = 0; k < pcBuses->GetPortView(j)->NumPortNames(); k++)
			{
				AssertNotNull(pcPins->GetPortView(pcBuses->GetPortView(j)->GetPortName(k)));
			}
		}
		SafeKill(pcPins);
		SafeKill(pcBuses);
	}

	pcBuses = NewLogic74TestPackage("540");
	AssertTrue(pcBuses->GetPortView("Y0")->IsInverting());
	AssertString("~{Y}", pcBuses->GetPortView("Y0")->GetText());
	AssertFalse(pcBuses->GetPortView("A0")->IsInverting());
	SafeKill(pcBuses);
	pcBuses = NewLogic74TestPackage("16373");
	AssertString("2D", pcBuses->GetPortView("2D0")->GetText());
	SafeKill(pcBuses);
}


//////////////////////////////////////////////////////////////////////////
//
// Each bit of a 273's buses is its chip's pin of that bit: two joined by
// one 8 bit trace.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74BusSimulation(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CLogic74PackageView*				pcFirst;
	CLogic74PackageView*				pcSecond;
	CTraceView*							pcTrace;
	SInt32Vec2							sOut;
	SInt32Vec2							sIn;
	size								i;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Logic 74 Buses");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);

	pcFirst = NewMalloc<CLogic74PackageView>();
	pcFirst->Init(0, 0, ROT_East, "U1", "LVC", false, "273");
	cCircuit.Add(pcFirst);
	pcSecond = NewMalloc<CLogic74PackageView>();
	pcSecond->Init(30, 0, ROT_East, "U2", "LVC", false, "273");
	cCircuit.Add(pcSecond);
	sOut = pcFirst->GetPortView("Q0")->GetGridPosition();
	sIn = pcSecond->GetPortView("D0")->GetGridPosition();
	AssertInt(sOut.y, sIn.y);
	pcTrace = cCircuit.AddTrace(sOut.x, sOut.y, sIn.x, sIn.y);

	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	AssertSize(8, pcFirst->GetPortView("Q0")->NumPorts(pcPath, &pSimulation));
	AssertSize(8, pcSecond->GetPortView("D0")->NumPorts(pcPath, &pSimulation));
	for (i = 0; i < 8; i++)
	{
		AssertNotNull(pcTrace->GetTrace(pcPath, &pSimulation, i));
		AssertTrue(pcFirst->GetPortView("Q0")->GetPort(pcPath, &pSimulation, i)->GetTrace() == pcTrace->GetTrace(pcPath, &pSimulation, i));
		AssertTrue(pcSecond->GetPortView("D0")->GetPort(pcPath, &pSimulation, i)->GetTrace() == pcTrace->GetTrace(pcPath, &pSimulation, i));
		AssertTrue((i == 0) || (pcTrace->GetTrace(pcPath, &pSimulation, i) != pcTrace->GetTrace(pcPath, &pSimulation, i - 1)));
	}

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
// The port is at (x, y).
//
//////////////////////////////////////////////////////////////////////////
static void AssertLogic74Port(int32 x, int32 y, CLogic74PackageView* pcPackage, const char* szPort)
{
	SInt32Vec2	sPort;

	AssertNotNull(pcPackage->GetPortView(szPort));
	sPort = pcPackage->GetPortView(szPort)->GetGridPosition();
	AssertInt(x, sPort.x);
	AssertInt(y, sPort.y);
}


//////////////////////////////////////////////////////////////////////////
//
// A package with a pin layout has its pins where the layout does, any it
// leaves out below them, and keeps it when it's saved.  A layout that
// isn't one of the part's pins is dropped.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74PinLayout(void)
{
	CCircuitView			cSaved;
	CCircuitView			cLoaded;
	CLogic74PackageView*	pcPackage;
	CFileUtil				cFileUtil;
	size					i;
	const char				szLayout[] = "MR=L0,CP=L2,D0=L4,D1=L6,D2=L8,D3=L10,D4=L12,D5=L14,D6=L16,D7=L18,Q0=R4,Q1=R6,Q2=R8,Q3=R10,Q4=R12,Q5=R14,Q6=R16,Q7=R18";
	const char*				aszWrong[] = { "OE=L0,CP=L2", "MR=L0,", "MR", "MR=X0", "MR=L", "MR=L-2", "MR=L99999", "M=L0", "MR2=L0" };

	cSaved.Init();
	pcPackage = NewLogic74SpacedPackage(0, "273", szLayout, true);
	cSaved.Add(pcPackage);

	//Without one, its clock and reset are below its data.
	pcPackage = NewLogic74SpacedPackage(40, "273", NULL, true);
	AssertString("", pcPackage->GetPinLayout());
	AssertTrue(pcPackage->GetPortView("CP")->GetGridPosition().y > pcPackage->GetPortView("D7")->GetGridPosition().y);
	cSaved.Add(pcPackage);

	//Half of a dual part: the other half is below it.
	pcPackage = NewLogic74SpacedPackage(80, "139", "1E=L0,1A1=L2,1A0=L4,1Y0=R2,1Y1=R4,1Y2=R6,1Y3=R8", false);
	AssertInt(pcPackage->GetPortView("1E")->GetGridPosition().y + 2, pcPackage->GetPortView("1A1")->GetGridPosition().y);
	AssertInt(pcPackage->GetPortView("1Y3")->GetGridPosition().y + 4, pcPackage->GetPortView("2A0")->GetGridPosition().y);
	AssertInt(pcPackage->GetPortView("1Y3")->GetGridPosition().y + 4, pcPackage->GetPortView("2Y0")->GetGridPosition().y);
	cSaved.Add(pcPackage);

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Logic74PinLayout.xml"));
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74PinLayout.xml"));
	AssertSize(3, cLoaded.NumComponents());
	pcPackage = (CLogic74PackageView*)cLoaded.GetComponent(0);
	AssertString(szLayout, pcPackage->GetPinLayout());
	AssertTrue(pcPackage->GetPortView("MR")->IsInverting());
	//The master reset's port is out past its bubble.
	AssertInt(-8, pcPackage->GetPortView("MR")->GetGridPosition().y);
	AssertLogic74Port(-5, -6, pcPackage, "CP");
	AssertLogic74Port(-5, -4, pcPackage, "D0");
	AssertLogic74Port(-5, 10, pcPackage, "D7");
	AssertLogic74Port(5, -4, pcPackage, "Q0");
	AssertLogic74Port(5, 10, pcPackage, "Q7");
	AssertString("", ((CLogic74PackageView*)cLoaded.GetComponent(1))->GetPinLayout());
	cLoaded.Kill();
	cSaved.Kill();
	cFileUtil.Delete("Output" _FS_ "Logic74PinLayout.xml");

	for (i = 0; i < sizeof(aszWrong) / sizeof(const char*); i++)
	{
		pcPackage = NewLogic74SpacedPackage(0, "273", aszWrong[i], true);
		AssertString("", pcPackage->GetPinLayout());
		AssertSize(18, pcPackage->NumPortViews());
		AssertTrue(pcPackage->GetPortView("MR")->GetGridPosition().y > pcPackage->GetPortView("D7")->GetGridPosition().y);
		SafeKill(pcPackage);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The smallest gap between the y of the view's ports on one side (x below
// its position, or above it), facing East.  0 if it has fewer than two.
//
//////////////////////////////////////////////////////////////////////////
static int32 GetSmallestPortGap(CComponentView* pcView, bool bLeft)
{
	CArrayInt	aiYs;
	size		i;
	size		j;
	int32		iGap;
	int32		iSmallest;
	SInt32Vec2	sPort;
	int32		iTemp;

	aiYs.Init();
	for (i = 0; i < pcView->NumPortViews(); i++)
	{
		sPort = pcView->GetPortView(i)->GetGridPosition();
		if ((sPort.x < pcView->GetPosition().x) == bLeft)
		{
			aiYs.Add(sPort.y);
		}
	}
	for (i = 0; i < aiYs.NumElements(); i++)
	{
		for (j = i + 1; j < aiYs.NumElements(); j++)
		{
			if (aiYs.GetValue(j) < aiYs.GetValue(i))
			{
				iTemp = aiYs.GetValue(i);
				aiYs.SetValue(i, aiYs.GetValue(j));
				aiYs.SetValue(j, iTemp);
			}
		}
	}
	iSmallest = 0;
	for (i = 1; i < aiYs.NumElements(); i++)
	{
		iGap = aiYs.GetValue(i) - aiYs.GetValue(i - 1);
		if ((iGap > 0) && ((iSmallest == 0) || (iGap < iSmallest)))
		{
			iSmallest = iGap;
		}
	}
	aiYs.Kill();
	return iSmallest;
}


//////////////////////////////////////////////////////////////////////////
//
// With a pin spacing of two (a KiCad import's) a block's pins, a gate
// array's and a three or four input gate's inputs are two grid units
// apart, and the spacing is saved and loaded.  With one they're as they
// were.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74PinSpacing(void)
{
	CCircuitView			cSaved;
	CCircuitView			cLoaded;
	CLogic74PackageView*	pcPackage;
	CLogic74UnitView*		pcUnit;
	CAndGateView*			pcAnd;
	CFileUtil				cFileUtil;
	size					i;

	cSaved.Init();
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", "LVC", false, "574");
	AssertInt(1, GetSmallestPortGap(pcPackage, true));
	AssertSize(4, pcPackage->NumPortViews());
	SafeKill(pcPackage);

	pcPackage = NewLogic74SpacedPackage(0, "574", NULL, true);
	AssertInt(2, GetSmallestPortGap(pcPackage, true));
	AssertInt(2, GetSmallestPortGap(pcPackage, false));
	cSaved.Add(pcPackage);

	pcPackage = NewLogic74SpacedPackage(30, "10", NULL, false);
	AssertInt(2, GetSmallestPortGap(pcPackage, true));
	cSaved.Add(pcPackage);

	pcUnit = NewMalloc<CLogic74UnitView>();
	pcUnit->Init(60, 0, ROT_East, "U3", "LVC", false, "11", 0, 2);
	AssertInt(2, GetSmallestPortGap(pcUnit, true));
	cSaved.Add(pcUnit);

	pcAnd = NewMalloc<CAndGateView>();
	pcAnd->Init(80, 0, ROT_East, "U4", "LVC", false, 4, 1);
	AssertInt(1, GetSmallestPortGap(pcAnd, true));
	SafeKill(pcAnd);
	pcAnd = NewMalloc<CAndGateView>();
	pcAnd->Init(80, 0, ROT_East, "U4", "LVC", false, 4, 1, 2);
	AssertInt(2, GetSmallestPortGap(pcAnd, true));
	cSaved.Add(pcAnd);

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Logic74Spacing.xml"));
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74Spacing.xml"));
	AssertSize(cSaved.NumComponents(), cLoaded.NumComponents());
	for (i = 0; i < cSaved.NumComponents(); i++)
	{
		AssertSize(cSaved.GetComponent(i)->NumPortViews(), cLoaded.GetComponent(i)->NumPortViews());
		AssertInt(2, GetSmallestPortGap(cLoaded.GetComponent(i), true));
		AssertInt(cSaved.GetComponent(i)->GetPortView(1)->GetGridPosition().y, cLoaded.GetComponent(i)->GetPortView(1)->GetGridPosition().y);
	}
	cLoaded.Kill();
	cSaved.Kill();
	cFileUtil.Delete("Output" _FS_ "Logic74Spacing.xml");
}


//////////////////////////////////////////////////////////////////////////
//
// A small part with a row of its own isn't the bigger part's: a 74LVC1G125 is
// one buffer, a 74LVC1G79 has only its data, clock and output, and a
// 74LVC1G98's inputs are labelled as its datasheet's.  A 74LVC1G74 is one of
// a 74LVC74's flip flops, but there's no 74LVC2G245.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74SmallParts(void)
{
	SLogic74PartType		sType;
	CLogic74PackageView*	pcPackage;

	AssertTrue(FindLogic74Part(&sType, "1G125"));
	AssertString("1G125", sType.psPart->szPartType);
	AssertInt(1, sType.iUnitCount);
	AssertTrue(FindLogic74Part(&sType, "1G74"));
	AssertString("74", sType.psPart->szPartType);
	AssertInt(1, sType.iUnitCount);
	AssertTrue(FindLogic74Part(&sType, "2G125"));
	AssertInt(2, sType.psPart->sParams.iGroups);
	AssertFalse(FindLogic74Part(&sType, "2G245"));

	pcPackage = NewLogic74TestPackage("1G125");
	AssertSize(3, pcPackage->NumPortViews());
	AssertTrue(pcPackage->GetPortView("OE")->IsInverting());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("1G126");
	AssertFalse(pcPackage->GetPortView("OE")->IsInverting());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("1G79");
	AssertSize(3, pcPackage->NumPortViews());
	AssertNotNull(pcPackage->GetPortView("CP"));
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("1G74");
	AssertSize(6, pcPackage->NumPortViews());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("1G157");
	AssertSize(4, pcPackage->NumPortViews());
	AssertNull(pcPackage->GetPortView("E"));
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("1G98");
	AssertSize(4, pcPackage->NumPortViews());
	AssertString("IN1", pcPackage->GetPortView("I0")->GetText());
	AssertString("IN0", pcPackage->GetPortView("I1")->GetText());
	AssertString("IN2", pcPackage->GetPortView("S")->GetText());
	SafeKill(pcPackage);

	pcPackage = NewLogic74TestPackage("257");
	AssertString("~{OE}", pcPackage->GetPortView("E")->GetText());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("543");
	AssertSize(8, pcPackage->NumPortViews());
	AssertTrue(pcPackage->GetPortView("LEAB")->IsInverting());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("2T45");
	AssertSize(5, pcPackage->NumPortViews());
	AssertNull(pcPackage->GetPortView("OE"));
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("164245");
	AssertSize(8, pcPackage->NumPortViews());
	SafeKill(pcPackage);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC4245's second supply: its own implied Vcc and rail, saved only when
// it has them, and its own power port when they're explicit, on the top of
// the box beside the first.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74TwoSupplies(void)
{
	CCircuitView			cSaved;
	CCircuitView			cLoaded;
	CLogic74PackageView*	pcPackage;
	CPortView*				pcVcc;
	CPortView*				pcGnd;
	CPortView*				pcSecond;
	SFloat64Bounds			sBox;
	CFileUtil				cFileUtil;

	pcPackage = NewLogic74TestPackage("245");
	AssertFalse(pcPackage->HasTwoSupplies());
	SafeKill(pcPackage);

	cSaved.Init();
	pcPackage = NewLogic74TestPackage("4245");
	AssertTrue(pcPackage->HasTwoSupplies());
	AssertFloat(0.0f, pcPackage->GetSecondImpliedVcc(), 3);
	pcPackage->SetImpliedVcc(5.0f);
	pcPackage->SetSecondImpliedVcc(3.3f);
	cSaved.Add(pcPackage);
	pcPackage = NewLogic74TestPackage("4245");
	pcPackage->SetPosition(30, 0);
	pcPackage->SetPowerRails("5V", "GND");
	AssertFalse(pcPackage->HasPowerRails());  //It needs both.
	pcPackage->SetPowerRails("5V", "GND", "3.3V");
	AssertTrue(pcPackage->HasPowerRails());
	cSaved.Add(pcPackage);

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Logic74TwoSupplies.xml"));
	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Logic74TwoSupplies.xml"));
	pcPackage = (CLogic74PackageView*)cLoaded.GetComponent(0);
	AssertFloat(5.0f, pcPackage->GetImpliedVcc(), 3);
	AssertFloat(3.3f, pcPackage->GetSecondImpliedVcc(), 3);
	AssertFalse(pcPackage->HasPowerRails());
	pcPackage = (CLogic74PackageView*)cLoaded.GetComponent(1);
	AssertString("5V", pcPackage->GetVccRail());
	AssertString("3.3V", pcPackage->GetSecondVccRail());
	AssertFloat(0.0f, pcPackage->GetSecondImpliedVcc(), 3);
	cLoaded.Kill();
	cSaved.Kill();
	cFileUtil.Delete("Output" _FS_ "Logic74TwoSupplies.xml");

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", "LVC", true, "4245");
	pcVcc = pcPackage->GetPortView("VCC");
	pcGnd = pcPackage->GetPortView("GND");
	pcSecond = pcPackage->GetPortView("VCCB");
	AssertNotNull(pcVcc);
	AssertNotNull(pcGnd);
	AssertNotNull(pcSecond);
	AssertTrue(pcPackage->GetLocalBounds(&sBox));
	AssertGridPosition(0, (int32)sBox.sMinimum.y, pcVcc);
	AssertGridPosition(2, (int32)sBox.sMinimum.y, pcSecond);
	AssertGridPosition(0, (int32)sBox.sMaximum.y, pcGnd);
	SafeKill(pcPackage);
}


//A part whose inputs are held at a voltage each, and what an output is to settle at.
struct SLogic74TestDrive
{
	const char*		szPartType;
	const char*		szFamily;
	float32			fVcc;
	float32			fSecondVcc;  //0 for a part with one supply.
	const char*		aszInputs[6];  //NULL after the last.
	float32			afVolts[6];
	const char*		szOutput;
	float32			fLowest;  //Between them, or undriven (NaN) if fHighest is 0.
	float32			fHighest;
};


//////////////////////////////////////////////////////////////////////////
//
// Runs the part, with its power implied, until nothing changes.
//
//////////////////////////////////////////////////////////////////////////
static void AssertLogic74PackageDrives(SLogic74TestDrive* psDrive)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CLogic74PackageView*				pcPackage;
	CArrayTemplatePtr<CTraceView>		apcTraces;
	CPowerSource*						pcSupply;
	CPortView*							pcPortView;
	SInt32Vec2							sPort;
	float32								fVoltage;
	size								uiInputs;
	size								i;

	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Logic 74 Drives");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);

	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, ROT_East, "U1", psDrive->szFamily, false, psDrive->szPartType);
	pcPackage->SetImpliedVcc(psDrive->fVcc);
	if (psDrive->fSecondVcc != 0)
	{
		pcPackage->SetSecondImpliedVcc(psDrive->fSecondVcc);
	}
	cCircuit.Add(pcPackage);
	uiInputs = 0;
	while ((uiInputs < 6) && (psDrive->aszInputs[uiInputs] != NULL))
	{
		uiInputs++;
	}
	apcTraces.Init();
	for (i = 0; i <= uiInputs; i++)
	{
		pcPortView = pcPackage->GetPortView((i < uiInputs) ? psDrive->aszInputs[i] : psDrive->szOutput);
		AssertNotNull(pcPortView);
		sPort = pcPortView->GetGridPosition();
		apcTraces.Add(cCircuit.AddTrace(sPort.x, sPort.y, sPort.x + ((sPort.x > 0) ? 5 : -5), sPort.y));
	}
	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	for (i = 0; i < uiInputs; i++)
	{
		pcSupply = &OTMalloc<CPowerSource>(pSimulation->GetSubcircuitTopSimulation(), "Supply", psDrive->afVolts[i]);
		AssertTrue(pcSupply->GetPowerOutPort()->ConnectLive(apcTraces.GetPtr(i)->GetTrace(pcPath, &pSimulation, 0), pSimulation->GetTimeline()));
	}
	pSimulation->GetTimeline()->Run();
	fVoltage = apcTraces.GetPtr(uiInputs)->GetTrace(pcPath, &pSimulation, 0)->GetVoltage(pSimulation->GetTime());
	if (psDrive->fHighest == 0)
	{
		AssertTrue(isnan(fVoltage));
	}
	else
	{
		AssertTrue((fVoltage >= psDrive->fLowest) && (fVoltage <= psDrive->fHighest));
	}

	apcTraces.Kill();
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
// A 74LVC4245 translating up, its B side, at an implied 3.3V, to its A side
// at 5V: a B input of 2.5V is high, and the A output it drives is 5V's.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74TwoSuppliesSimulation(void)
{
	SLogic74TestDrive	sDrive = { "4245", "LVC", 5.0f, 3.3f, { "B0", "DIR", "OE" }, { 2.5f, 0.0f, 0.0f }, "A0", 4.0f, 5.0f };

	AssertLogic74PackageDrives(&sDrive);
}


//////////////////////////////////////////////////////////////////////////
//
// Each bus switch carries a level either way to the pin it joins, and no
// more than it passes: 4V of a 74CBT's 5V.  Off, or another input selected,
// it carries nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74BusSwitches(void)
{
	SLogic74TestDrive	asDrives[] =
	{
		{ "3244", "CBT", 5.0f, 0.0f, { "1OE", "1A2" }, { 0.0f, 5.0f }, "1B2", 3.9f, 4.1f },
		{ "3244", "CBT", 5.0f, 0.0f, { "1OE", "1B2" }, { 0.0f, 5.0f }, "1A2", 3.9f, 4.1f },
		{ "3244", "CBT", 5.0f, 0.0f, { "1OE", "2OE", "1A2" }, { 5.0f, 0.0f, 5.0f }, "1B2", 0.0f, 0.0f },
		{ "3257", "CBT", 5.0f, 0.0f, { "E", "S", "3I1" }, { 0.0f, 5.0f, 3.0f }, "3Y", 2.9f, 3.1f },
		{ "3257", "CBT", 5.0f, 0.0f, { "E", "S", "3Y" }, { 0.0f, 0.0f, 3.0f }, "3I1", 0.0f, 0.0f },
		{ "3251", "PI3B", 3.3f, 0.0f, { "E", "S0", "S1", "S2", "I5" }, { 0.0f, 3.3f, 0.0f, 3.3f, 3.3f }, "Y", 3.2f, 3.4f },
		{ "3251", "PI3B", 3.3f, 0.0f, { "E", "S0", "S1", "S2", "Y" }, { 0.0f, 3.3f, 0.0f, 3.3f, 5.0f }, "I5", 3.2f, 3.4f },
		{ "3253", "QS", 5.0f, 0.0f, { "1E", "2E", "S0", "S1", "2I2" }, { 5.0f, 0.0f, 0.0f, 5.0f, 5.0f }, "2Y", 3.9f, 4.1f },
		{ "0204", "LSF", 3.3f, 5.0f, { "OE", "B3" }, { 3.3f, 5.0f }, "A3", 3.2f, 3.4f },
		{ "0204", "LSF", 3.3f, 5.0f, { "OE", "B3" }, { 0.0f, 5.0f }, "A3", 0.0f, 0.0f },
	};
	CLogic74PackageView*	pcPackage;
	CChars					sz;
	size					i;

	for (i = 0; i < sizeof(asDrives) / sizeof(SLogic74TestDrive); i++)
	{
		AssertLogic74PackageDrives(&asDrives[i]);
	}

	pcPackage = NewLogic74TestPackage("3257");
	AssertString("1B2", pcPackage->GetPortView("1I1")->GetText());
	AssertString("1A", pcPackage->GetPortView("1Y")->GetText());
	SafeKill(pcPackage);

	//All but the 74CBTs are numbered without the 74.
	sz.Init();
	GetLogic74PartNumber(&sz, "QS", "3253");
	AssertString("QS3253", sz.Text());
	sz.Kill();
	sz.Init();
	GetLogic74PartNumber(&sz, "CBT", "3244");
	AssertString("74CBT3244", sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Each cleared, loaded or disabled, and what that puts on its outputs.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74Counters(void)
{
	SLogic74TestDrive	asDrives[] =
	{
		{ "193", "HCT", 5.0f, 0.0f, { "MR", "PL", "CPU", "CPD" }, { 5.0f, 5.0f, 5.0f, 0.0f }, "TCD", 0.0f, 0.2f },
		{ "193", "HCT", 5.0f, 0.0f, { "MR", "PL", "CPU", "CPD", "D2" }, { 0.0f, 0.0f, 5.0f, 5.0f, 5.0f }, "Q2", 4.8f, 5.0f },
		{ "4040", "HCT", 5.0f, 0.0f, { "MR", "CP" }, { 5.0f, 5.0f }, "Q11", 0.0f, 0.2f },
		{ "590", "HC", 5.0f, 0.0f, { "MRC", "CE", "OE", "CPC", "CPR" }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, "RCO", 4.8f, 5.0f },
		{ "595", "LVC", 3.3f, 0.0f, { "MR", "DS", "OE", "SHCP", "STCP" }, { 0.0f, 3.3f, 0.0f, 0.0f, 0.0f }, "Q7S", 0.0f, 0.3f },
		{ "40105", "HCT", 5.0f, 0.0f, { "MR", "SI", "SO", "OE" }, { 5.0f, 0.0f, 5.0f, 0.0f }, "DIR", 4.8f, 5.0f },
		{ "40105", "HCT", 5.0f, 0.0f, { "MR", "SI", "SO", "OE" }, { 5.0f, 0.0f, 5.0f, 5.0f }, "Q0", 0.0f, 0.0f },
	};
	CLogic74PackageView*	pcPackage;
	size					i;

	for (i = 0; i < sizeof(asDrives) / sizeof(SLogic74TestDrive); i++)
	{
		AssertLogic74PackageDrives(&asDrives[i]);
	}

	//The outputs of the two with a storage register are a bus, and a 74HCT4040's clock counts as it falls.
	pcPackage = NewLogic74TestPackage("595");
	AssertSize(8, pcPackage->GetPortView("Q0")->NumPortNames());
	AssertFalse(pcPackage->GetPortView("Q7S")->IsInverting());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("590");
	AssertSize(8, pcPackage->GetPortView("Q0")->NumPortNames());
	AssertTrue(pcPackage->GetPortView("RCO")->IsInverting());
	SafeKill(pcPackage);
	pcPackage = NewLogic74TestPackage("4040");
	AssertTrue(pcPackage->GetPortView("CP")->IsInverting());
	AssertSize(1, pcPackage->GetPortView("Q11")->NumPortNames());
	SafeKill(pcPackage);
}


//////////////////////////////////////////////////////////////////////////
//
// The counters, the shift register and the FIFO.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74CountersRender(void)
{
	CCircuitView			cCircuit;
	CCircuitColours			cColours;
	Ptr<CCircuitFonts>		pFonts;
	CLogic74PackageView*	pcPackage;
	int						i;
	const char*				aszPackages[][2] = { { "193", "HCT" }, { "4040", "HCT" }, { "590", "HC" }, { "595", "LVC" }, { "40105", "HCT" } };

	ObjectsInit();
	pFonts = LoadTestCircuitFonts();
	cColours.InitLogicim();
	cCircuit.Init();
	for (i = 0; i < 5; i++)
	{
		pcPackage = NewMalloc<CLogic74PackageView>();
		pcPackage->Init(-32 + 16 * i, 0, ROT_East, "U2", aszPackages[i][1], false, aszPackages[i][0]);
		cCircuit.Add(pcPackage);
	}
	AssertRenderedCircuit(&cCircuit, &cColours, 1800, 600, 2, NULL, NULL, true, "Logic74Counters", &pFonts);

	cCircuit.Kill();
	KillTestCircuitFonts(&pFonts);
	pFonts = NULL;
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// The parts whose pins aren't another part's, and explicit power ports.
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74MoreBlocksRender(void)
{
	CCircuitView			cCircuit;
	CCircuitColours			cColours;
	Ptr<CCircuitFonts>		pFonts;
	CLogic74PackageView*	pcPackage;
	int						i;
	const char*				aszPackages[] = { "543", "4245", "257", "126", "163", "1G79", "1G98", "1G125", "1G157", "2T45" };

	ObjectsInit();
	pFonts = LoadTestCircuitFonts();
	cColours.InitLogicim();
	cCircuit.Init();
	for (i = 0; i < 10; i++)
	{
		pcPackage = NewMalloc<CLogic74PackageView>();
		pcPackage->Init(-32 + 16 * (i % 5), (i < 5) ? -8 : 14, ROT_East, "U2", "LVC", (i == 1) || (i == 9), aszPackages[i]);
		cCircuit.Add(pcPackage);
	}
	AssertRenderedCircuit(&cCircuit, &cColours, 1800, 1000, 2, NULL, NULL, true, "Logic74MoreBlocks", &pFonts);

	cCircuit.Kill();
	KillTestCircuitFonts(&pFonts);
	pFonts = NULL;
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestLogic74Views(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestLogic74Parts();
	TestLogic74PinSpacing();
	TestLogic74PackageViewGeometry();
	TestLogic74UnitViewGeometry();
	TestLogic74ViewsFile();
	TestLogic74ViewsSimulation();
	TestLogic74ViewsRender();
	TestLogic74BlocksRender();
	TestLogic74ResetRegister();
	TestLogic74Buses();
	TestLogic74BusParts();
	TestLogic74BusSimulation();
	TestLogic74PinLayout();
	TestLogic74SmallParts();
	TestLogic74TwoSupplies();
	TestLogic74TwoSuppliesSimulation();
	TestLogic74BusSwitches();
	TestLogic74Counters();
	TestLogic74CountersRender();
	TestLogic74MoreBlocksRender();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

