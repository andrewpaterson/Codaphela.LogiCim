#include "BaseLib/ConstructorCall.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/Timeline.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "LogicimLib/AndGateView.h"
#include "LogicimLib/OrGateView.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/FlipFlopView.h"
#include "LogicimLib/CounterView.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/LabelView.h"
#include "LogicimLib/TunnelView.h"
#include "LogicimLib/PlugView.h"
#include "LogicimLib/W65C816View.h"
#include "LogicimLib/65C64View.h"
#include "LogicimLib/OscilloscopeView.h"
#include "LogicimLib/SplitterView.h"
#include "LogicimLib/ComponentViewFactory.h"
#include "LogicimLib/CircuitFile.h"
#include "TestLib/Assert.h"
#include "TestLogicimRender.h"


//////////////////////////////////////////////////////////////////////////
//
// One of each view, with properties other than the defaults.  Some are
// mirrored.
//
//////////////////////////////////////////////////////////////////////////
void AddEveryCircuitFileView(CCircuitView* pcCircuit)
{
	CAndGateView*		pcAnd;
	CNandGateView*		pcNand;
	COrGateView*		pcOr;
	CNorGateView*		pcNor;
	CXorGateView*		pcXor;
	CXnorGateView*		pcXnor;
	CBufferView*		pcBuffer;
	CInverterView*		pcInverter;
	CGroundView*		pcGround;
	CConstantView*		pcConstant;
	CProbeView*			pcProbe;
	CDTypeFlipFlopView*	pcFlipFlop;
	CCounterView*		pcCounter;
	SInt32Bounds		sBox;
	SFloat64Bounds		sFloatBox;
	CClockView*			pcClock;
	CPositivePowerView*	pcPower;
	CPinView*			pcPin;
	CW65C816View*		pcMPU;
	COscilloscopeView*	pcScope;
	CSplitterView*		pcSplitter;
	CTunnelView*		pcTunnel;
	CPlugView*			pcPlug;
	SPlugEnd			asEnds[NUM_PLUG_ENDS];
	CLabelView*			pcLabel;
	C65C64View*			pc65C64;
	SSplitterParams		sSplitter;
	SOscilloscopeParams	sScope;

	pcAnd = NewMalloc<CAndGateView>();
	pcAnd->Init(-30, -5, ROT_East, "U1", "LVC", false, 2, 1);
	pcCircuit->Add(pcAnd);
	pcNand = NewMalloc<CNandGateView>();
	pcNand->Init(-20, -5, ROT_West, "Nand <&> \"1\"", "HC", true, 3, 1);
	pcNand->SetMirrored(true);
	pcCircuit->Add(pcNand);
	pcOr = NewMalloc<COrGateView>();
	pcOr->Init(-10, -5, ROT_South, "", "LVC", false, 4, 2);
	pcCircuit->Add(pcOr);
	pcNor = NewMalloc<CNorGateView>();
	pcNor->Init(0, -5, ROT_North, "", "LVC", false, 2, 1);
	pcCircuit->Add(pcNor);
	pcXor = NewMalloc<CXorGateView>();
	pcXor->Init(10, -5, ROT_East, "", "LVC", false, 2, 1);
	pcCircuit->Add(pcXor);
	pcXnor = NewMalloc<CXnorGateView>();
	pcXnor->Init(20, -5, ROT_East, "", "LVC", false, 5, 1);
	pcCircuit->Add(pcXnor);
	pcBuffer = NewMalloc<CBufferView>();
	pcBuffer->Init(30, -5, ROT_East, "", "LVC", false, 3, 8);
	pcCircuit->Add(pcBuffer);
	pcInverter = NewMalloc<CInverterView>();
	pcInverter->Init(-3, 6, ROT_East, "", "LVC", false, 1, 1);
	pcCircuit->Add(pcInverter);
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, 6, ROT_North, "G");
	pcCircuit->Add(pcGround);
	sBox.Init(SInt32Vec2(-3, -1), SInt32Vec2(0, 1));
	pcConstant = NewMalloc<CConstantView>();
	pcConstant->Init(-20, 12, ROT_East, "K", "LVC", false, 8, RADIX_Hexadecimal, &sBox);
	pcCircuit->Add(pcConstant);
	sBox.Init(SInt32Vec2(-7, -1), SInt32Vec2(0, 2));
	pcProbe = NewMalloc<CProbeView>();
	pcProbe->Init(-10, 12, ROT_West, "P", "HC", true, 4, RADIX_Decimal, &sBox);
	pcCircuit->Add(pcProbe);
	pcFlipFlop = NewMalloc<CDTypeFlipFlopView>();
	pcFlipFlop->Init(5, 12, ROT_East, "F", "LVC", true);
	pcFlipFlop->SetMirrored(true);
	pcCircuit->Add(pcFlipFlop);
	pcCounter = NewMalloc<CCounterView>();
	pcCounter->Init(25, 12, ROT_South, "C", "LVC", false, 8, 200);
	pcCircuit->Add(pcCounter);
	pcClock = NewMalloc<CClockView>();
	pcClock->Init(40, -5, ROT_East, "Clk", "LVC", false, 1000000, true);
	pcCircuit->Add(pcClock);
	pcPower = NewMalloc<CPositivePowerView>();
	pcPower->Init(-35, 6, ROT_South, "+5", 5.0f);
	pcCircuit->Add(pcPower);
	sBox.Init(SInt32Vec2(-3, -1), SInt32Vec2(0, 1));
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(-25, 20, ROT_East, "D", "LVC", false, 4, RADIX_Binary, &sBox);
	pcPin->SetSubcircuitAppearance(PA_Right, PAN_Positive, 2, true, false);
	pcCircuit->Add(pcPin);
	pcMPU = NewMalloc<CW65C816View>();
	pcMPU->Init(0, 30, ROT_East, "MPU", "LVC", false);
	pcCircuit->Add(pcMPU);
	pcScope = NewMalloc<COscilloscopeView>();
	sScope.Init(2);
	sScope.iNumberOfDivsWide = 8;
	sScope.iSamplesPerDiv = 4;
	sScope.iDivHeight = 3;
	sScope.fSampleFrequency = 1000000000;
	pcScope->Init(30, 20, ROT_East, "Scope", "LVC", &sScope);
	pcCircuit->Add(pcScope);
	pcSplitter = NewMalloc<CSplitterView>();
	sSplitter.Init(8, 2);
	pcSplitter->Init(10, 6, ROT_North, "", &sSplitter);
	pcSplitter->SetMirrored(true);
	pcCircuit->Add(pcSplitter);
	sFloatBox.Init(SFloat64Vec2(0, -0.75), SFloat64Vec2(3.25, 0.75));
	pcTunnel = NewMalloc<CTunnelView>();
	pcTunnel->Init(14, 6, ROT_North, "Bus", false, &sFloatBox);
	pcCircuit->Add(pcTunnel);
	sFloatBox.Init(SFloat64Vec2(-0.25, -0.5), SFloat64Vec2(2.25, 0.5));
	pcLabel = NewMalloc<CLabelView>();
	pcLabel->Init(-40, 0, ROT_West, "Note", TA_Centre, true, false, true, &sFloatBox);
	pcCircuit->Add(pcLabel);
	sFloatBox.Init(SFloat64Vec2(-4.5, -1.5), SFloat64Vec2(4.5, 1.5));
	asEnds[0].Init("Card", "J1");
	asEnds[1].Init("Main: 2", "DEV3");
	pcPlug = NewMalloc<CPlugView>();
	pcPlug->Init(-40, 10, ROT_East, "", asEnds, &sFloatBox);
	pcCircuit->Add(pcPlug);
	asEnds[0].Kill();
	asEnds[1].Kill();
	pc65C64 = NewMalloc<C65C64View>();
	pc65C64->Init(70, 30, ROT_East, "CPU", "LVC", false);
	pcCircuit->Add(pc65C64);
	pcCircuit->AddTraces(-8, 6, -4, 7);
	pcCircuit->AddTrace(-1, 6, 6, 6);
}


//////////////////////////////////////////////////////////////////////////
//
// The format: a view's properties as attributes, then the wires.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFileXML(void)
{
	CCircuitView	cCircuit;
	CXMLWriter		cWriter;
	char			szExpected[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
<Logicim version=\"2\">\n\
  <Circuit>\n\
    <AndGate name=\"U1\" x=\"-30\" y=\"-5\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"2\" inputWidth=\"1\"/>\n\
    <NandGate name=\"Nand &lt;&amp;&gt; &quot;1&quot;\" x=\"-20\" y=\"-5\" rotation=\"West\" mirrored=\"true\" family=\"HC\" explicitPowerPorts=\"true\" inputCount=\"3\" inputWidth=\"1\"/>\n\
    <OrGate name=\"\" x=\"-10\" y=\"-5\" rotation=\"South\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"4\" inputWidth=\"2\"/>\n\
    <NorGate name=\"\" x=\"0\" y=\"-5\" rotation=\"North\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"2\" inputWidth=\"1\"/>\n\
    <XorGate name=\"\" x=\"10\" y=\"-5\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"2\" inputWidth=\"1\"/>\n\
    <XnorGate name=\"\" x=\"20\" y=\"-5\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"5\" inputWidth=\"1\"/>\n\
    <Buffer name=\"\" x=\"30\" y=\"-5\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"3\" inputWidth=\"8\"/>\n\
    <Inverter name=\"\" x=\"-3\" y=\"6\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"1\" inputWidth=\"1\"/>\n\
    <Ground name=\"G\" x=\"-8\" y=\"6\" rotation=\"North\"/>\n\
    <Constant name=\"K\" x=\"-20\" y=\"12\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" bitWidth=\"8\" radix=\"hexadecimal\" left=\"-3\" top=\"-1\" right=\"0\" bottom=\"1\"/>\n\
    <Probe name=\"P\" x=\"-10\" y=\"12\" rotation=\"West\" family=\"HC\" explicitPowerPorts=\"true\" bitWidth=\"4\" radix=\"decimal\" left=\"-7\" top=\"-1\" right=\"0\" bottom=\"2\"/>\n\
    <DTypeFlipFlop name=\"F\" x=\"5\" y=\"12\" rotation=\"East\" mirrored=\"true\" family=\"LVC\" explicitPowerPorts=\"true\"/>\n\
    <Counter name=\"C\" x=\"25\" y=\"12\" rotation=\"South\" family=\"LVC\" explicitPowerPorts=\"false\" bitWidth=\"8\" terminalValue=\"200\"/>\n\
    <Clock name=\"Clk\" x=\"40\" y=\"-5\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" frequency=\"1000000\" inverseOut=\"true\"/>\n\
    <PositivePower name=\"+5\" x=\"-35\" y=\"6\" rotation=\"South\" voltage=\"5\"/>\n\
    <Pin name=\"D\" x=\"-25\" y=\"20\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" bitWidth=\"4\" radix=\"binary\" left=\"-3\" top=\"-1\" right=\"0\" bottom=\"1\" alignment=\"right\" anchour=\"positive\" weight=\"2\" inverting=\"true\" clockNotch=\"false\"/>\n\
    <W65C816 name=\"MPU\" x=\"0\" y=\"30\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\"/>\n\
    <Oscilloscope name=\"Scope\" x=\"30\" y=\"20\" rotation=\"East\" family=\"LVC\" inputCount=\"2\" numberOfDivsWide=\"8\" samplesPerDiv=\"4\" divHeight=\"3\" sampleFrequency=\"1000000000\"/>\n\
    <Splitter name=\"\" x=\"10\" y=\"6\" rotation=\"North\" mirrored=\"true\" bitWidth=\"8\" fanOut=\"2\" gridSpacing=\"2\" appearance=\"left_handed\" endOffset=\"-1\" splitIndices=\"0 0 0 0 1 1 1 1\"/>\n\
    <Tunnel name=\"Bus\" x=\"14\" y=\"6\" rotation=\"North\" doubleSided=\"false\" left=\"0\" top=\"-0.75\" right=\"3.25\" bottom=\"0.75\"/>\n\
    <Label name=\"Note\" x=\"-40\" y=\"0\" rotation=\"West\" alignment=\"center\" bold=\"true\" fill=\"false\" border=\"true\" left=\"-0.25\" top=\"-0.5\" right=\"2.25\" bottom=\"0.5\"/>\n\
    <Plug name=\"\" x=\"-40\" y=\"10\" rotation=\"East\" board1=\"Card\" connector1=\"J1\" board2=\"Main: 2\" connector2=\"DEV3\" left=\"-4.5\" top=\"-1.5\" right=\"4.5\" bottom=\"1.5\"/>\n\
    <MPU65C64 name=\"CPU\" x=\"70\" y=\"30\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\"/>\n\
    <Trace x0=\"-8\" y0=\"6\" x1=\"-4\" y1=\"6\"/>\n\
    <Trace x0=\"-4\" y0=\"6\" x1=\"-4\" y1=\"7\"/>\n\
    <Trace x0=\"-1\" y0=\"6\" x1=\"6\" y1=\"6\"/>\n\
  </Circuit>\n\
</Logicim>\n";

	cCircuit.Init();
	AddEveryCircuitFileView(&cCircuit);
	cWriter.Init();
	SaveCircuitXML(&cCircuit, &cWriter);
	AssertString(szExpected, cWriter.GetText());
	cWriter.Kill();
	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every view the factory knows makes itself and names itself the same way.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFileFactory(void)
{
	size				i;
	CComponentView*		pcView;

	AssertSize(51, NumComponentViewTypes());
	for (i = 0; i < NumComponentViewTypes(); i++)
	{
		pcView = NewComponentView(GetComponentViewXMLName(i));
		AssertNotNull(pcView);
		AssertString(GetComponentViewXMLName(i), pcView->GetXMLName());
		free(pcView);
	}
	AssertNull(NewComponentView("Toaster"));
	AssertTrue(GetComponentViewXMLName(NumComponentViewTypes()) == NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// A loaded circuit saves the same, has the same ports in the same places
// and simulates and draws as the one saved.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFileRoundTrip(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cSaved;
	CCircuitView						cLoaded;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CCircuitColours						cColours;
	CXMLWriter							cSavedText;
	CXMLWriter							cLoadedText;
	CFileUtil							cFileUtil;
	size								i;
	size								j;
	CComponentView*						pcSaved;
	CComponentView*						pcLoaded;
	SInt32Vec2							sSavedPosition;
	SInt32Vec2							sLoadedPosition;

	cSaved.Init();
	AddEveryCircuitFileView(&cSaved);
	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "Every.xml"));

	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "Every.xml"));
	AssertSize(cSaved.NumComponents(), cLoaded.NumComponents());
	AssertSize(cSaved.NumTraces(), cLoaded.NumTraces());

	cSavedText.Init();
	SaveCircuitXML(&cSaved, &cSavedText);
	cLoadedText.Init();
	SaveCircuitXML(&cLoaded, &cLoadedText);
	AssertString(cSavedText.GetText(), cLoadedText.GetText());
	cLoadedText.Kill();
	cSavedText.Kill();

	for (i = 0; i < cSaved.NumComponents(); i++)
	{
		pcSaved = cSaved.GetComponent(i);
		pcLoaded = cLoaded.GetComponent(i);
		AssertString(pcSaved->GetType(), pcLoaded->GetType());
		AssertSize(pcSaved->NumPortViews(), pcLoaded->NumPortViews());
		for (j = 0; j < pcSaved->NumPortViews(); j++)
		{
			sSavedPosition = pcSaved->GetPortView(j)->GetGridPosition();
			sLoadedPosition = pcLoaded->GetPortView(j)->GetGridPosition();
			AssertInt(sSavedPosition.x, sLoadedPosition.x);
			AssertInt(sSavedPosition.y, sLoadedPosition.y);
			AssertSize(pcSaved->GetPortView(j)->NumPortNames(), pcLoaded->GetPortView(j)->NumPortNames());
		}
	}
	cLoaded.Kill();
	cSaved.Kill();

	//The circuit of TestCircuitViewGroundDrivesInverters, from its file, draws as that test's reference.
	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Ground");
	cLoaded.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cLoaded);
	cColours.InitLogicim();
	AssertTrue(LoadCircuitFile(&cLoaded, "Input" _FS_ "GroundInverters.xml"));
	AssertTrue(cLoaded.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	pSimulation->GetTimeline()->Run();
	AssertRenderedCircuit(&cLoaded, &cColours, 420, 160, 2, pcPath, &pSimulation, true, "GroundInverters");
	cLoaded.Kill();
	cPaths.Kill();
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cFamilies.Kill();
	ObjectsDiscard();
	ObjectsKill();

	cFileUtil.Delete("Output" _FS_ "Every.xml");
	cFileUtil.RemoveDir("Output");
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool LoadCircuitText(CCircuitView* pcCircuit, const char* szText)
{
	CTextFile	cText;
	CFileUtil	cFileUtil;
	bool		bResult;

	cFileUtil.MakeDir("Output");
	cText.Init(szText);
	cText.Write("Output" _FS_ "Bad.xml");
	cText.Kill();
	bResult = LoadCircuitFile(pcCircuit, "Output" _FS_ "Bad.xml");
	cFileUtil.Delete("Output" _FS_ "Bad.xml");
	cFileUtil.RemoveDir("Output");
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// An IC's implied VCC is loaded after its view is made (its Init sets it
// to none) and saved only when it has one.  It must be a voltage.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFileImpliedVCC(void)
{
	CCircuitView		cCircuit;
	CIntegratedCircuitView*	pcInverter;
	CXMLWriter			cWriter;
	SLogConfig			sLogConfig;
	char				szHeader[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	CChars				sz;

	cCircuit.Init();
	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Inverter x=\"1\" y=\"2\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" impliedVCC=\"3.3\" inputCount=\"1\" inputWidth=\"1\"/>");
	sz.Append("<Inverter x=\"1\" y=\"6\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" inputCount=\"1\" inputWidth=\"1\"/></Circuit></Logicim>\n");
	AssertTrue(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();
	AssertSize(2, cCircuit.NumComponents());
	pcInverter = cCircuit.GetComponent(0)->GetIntegratedCircuitView();
	AssertNotNull(pcInverter);
	AssertFloat(3.3f, pcInverter->GetImpliedVcc(), 3);
	AssertFloat(0.0f, cCircuit.GetComponent(1)->GetIntegratedCircuitView()->GetImpliedVcc(), 3);

	cWriter.Init();
	cCircuit.GetComponent(0)->SaveXML(&cWriter);
	AssertTrue(strstr(cWriter.GetText(), "impliedVCC=\"3.") != NULL);  //Float32s are saved in full: "3.29999995".
	cWriter.Kill();
	cWriter.Init();
	cCircuit.GetComponent(1)->SaveXML(&cWriter);
	AssertTrue(strstr(cWriter.GetText(), "impliedVCC") == NULL);
	cWriter.Kill();
	cCircuit.Kill();

	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	cCircuit.Init();
	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Inverter x=\"1\" y=\"2\" rotation=\"East\" family=\"LVC\" explicitPowerPorts=\"false\" impliedVCC=\"lots\" inputCount=\"1\" inputWidth=\"1\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();
	cCircuit.Kill();
	gcLogger.SetConfig(&sLogConfig);
}


//////////////////////////////////////////////////////////////////////////
//
// Files that can't be read fail and leave what was read before the
// problem.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFileErrors(void)
{
	CCircuitView	cCircuit;
	SLogConfig		sLogConfig;
	char			szHeader[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	CChars			sz;

	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();

	cCircuit.Init();
	AssertFalse(LoadCircuitFile(&cCircuit, "Output" _FS_ "Missing.xml"));

	sz.Init(szHeader);
	sz.Append("<Circuit/>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"1\"><Circuit/></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Ground x=\"1\" y=\"2\" rotation=\"South\"/><Toaster/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	AssertSize(1, cCircuit.NumComponents());
	AssertString("", cCircuit.GetComponent(0)->GetName());
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Ground x=\"1\" y=\"two\" rotation=\"South\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Ground x=\"1\" y=\"2\" rotation=\"Up\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Ground x=\"1\" y=\"2\" rotation=\"South\" mirrored=\"yes\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><AndGate x=\"1\" y=\"2\" rotation=\"East\" inputCount=\"2\" inputWidth=\"1\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><OrGate x=\"1\" y=\"2\" rotation=\"East\" family=\"LVC\" inputCount=\"0\" inputWidth=\"1\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><Trace x0=\"1\" y0=\"2\" x1=\"3\"/></Circuit></Logicim>\n");
	AssertFalse(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();

	//Explicit power ports default to implicit; nothing else was added by the failures.
	sz.Init(szHeader);
	sz.Append("<Logicim version=\"2\"><Circuit><OrGate x=\"1\" y=\"2\" rotation=\"East\" family=\"LVC\" inputCount=\"3\" inputWidth=\"1\"/></Circuit></Logicim>\n");
	AssertTrue(LoadCircuitText(&cCircuit, sz.Text()));
	sz.Kill();
	AssertSize(2, cCircuit.NumComponents());
	AssertSize(0, cCircuit.NumTraces());
	AssertFalse(((CIntegratedCircuitView*)cCircuit.GetComponent(1))->IsExplicitPowerPorts());
	AssertSize(4, cCircuit.GetComponent(1)->NumPortViews());
	cCircuit.Kill();

	gcLogger.SetConfig(&sLogConfig);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitFile(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestCircuitFileXML();
	TestCircuitFileFactory();
	TestCircuitFileRoundTrip();
	TestCircuitFileErrors();
	TestCircuitFileImpliedVCC();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

