#include "BaseLib/TextFile.h"
#include <math.h>
#include <string.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/Logger.h"
#include "BaseLib/MemoryFile.h"
#include "BaseLib/StringHelper.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "MicroprocessorLib/LogicPort.h"
#include "MicroprocessorLib/IntegratedCircuit.h"
#include "MicroprocessorLib/SubcircuitInstance.h"
#include "LogicimLib/ClockView.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/Logic74View.h"
#include "MicroprocessorLib/PowerSource.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/LabelView.h"
#include "TestLogicimRender.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "LogicimLib/CircuitEditor.h"
#include "BaseLib/UndoStack.h"
#include "BaseLib/ArrayElementNotFound.h"
#include "LogicimLib/ComponentLibraries.h"
#include "LogicimLib/ComponentProperties.h"
#include "LogicimLib/Radix.h"
#include "LogicimLib/ComponentPlacement.h"
#include "LogicimLib/ComponentViewFactory.h"
#include "BaseLib/PointerFunctions.h"
#include "SupportLib/Image.h"
#include "SupportLib/GeometryMap.h"
#include "SupportLib/SpriteMap.h"
#include "TestLib/Assert.h"


Ptr<CCircuitFonts> LoadTestCircuitFonts(void);
void KillTestCircuitFonts(CCircuitFonts* pcFonts);
void AssertGridPosition(int32 x, int32 y, CPortView* pcPortView);


//////////////////////////////////////////////////////////////////////////
//
// An editor and the families its components are made in.
//
//////////////////////////////////////////////////////////////////////////
struct SEditorTest
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitFonts>					pFonts;
	Ptr<CCircuitEditor>					pEditor;

	//The editor is rooted, and so are its fonts when it has them.
	void Init(bool bFonts = false)
	{
		ObjectsInit();
		CEvent::ResetNextID();
		CTrace::ResetNextID();
		CViewPath::ResetNextID();
		cFamilies.Init();
		AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
		if (bFonts)
		{
			pFonts = LoadTestCircuitFonts();
		}
		pEditor = OTMallocHeldByRoot<CCircuitEditor>(&cFamilies, pFonts);
	}

	//Rooted objects leave the root changed; it isn't checked.
	void Kill(void)
	{
		if (pEditor.IsNotNull())
		{
			ORoot()->Remove(pEditor);
			pEditor = NULL;
		}
		if (pFonts.IsNotNull())
		{
			KillTestCircuitFonts(&pFonts);
			pFonts = NULL;
		}
		cFamilies.Kill();
		ObjectsFlush();
		ObjectsKill(false);
	}

	void PointAt(float64 x, float64 y)
	{
		SFloat64Vec2	sPosition;

		sPosition.Init(x, y);
		pEditor->PointerMoved(sPosition);
	}

	void Press(float64 x, float64 y)
	{
		SFloat64Vec2	sPosition;

		sPosition.Init(x, y);
		pEditor->PointerMoved(sPosition);
		pEditor->ButtonPressed(sPosition);
	}

	void Release(float64 x, float64 y)
	{
		SFloat64Vec2	sPosition;

		sPosition.Init(x, y);
		pEditor->PointerMoved(sPosition);
		pEditor->ButtonReleased(sPosition);
	}

	void Click(float64 x, float64 y)
	{
		Press(x, y);
		Release(x, y);
	}

	void Drag(float64 x0, float64 y0, float64 x1, float64 y1)
	{
		Press(x0, y0);
		Release(x1, y1);
	}

	void Run(void)
	{
		pEditor->GetSimulation()->GetTimeline()->Run();
	}

	int GetLevel(int32 x, int32 y)
	{
		return GetEditorLevel(&pEditor, &cFamilies, x, y);
	}

	//The level of the wire through the grid point in the editor's simulation, TV_Unsettled when nothing drives it.
	//Wires are looked up afresh as edits replace them.
	static int GetEditorLevel(CCircuitEditor* pcEditor, CFamilyVoltageConfigurationStore* pcFamilies, int32 x, int32 y)
	{
		CFamilyVoltageConfiguration*	pcFamily;
		CTraceView*						pcTrace;
		CTrace*							pcSimulated;
		float32							fVoltage;
		SInt32Vec2						sPoint;

		sPoint.Init(x, y);
		pcTrace = pcEditor->GetCircuit()->GetTraceAt(sPoint);
		if (pcTrace == NULL)
		{
			return -2;
		}
		pcSimulated = pcTrace->GetTrace(pcEditor->GetViewPath(), pcEditor->GetSimulation(), 0);
		if (pcSimulated == NULL)
		{
			return -1;
		}
		fVoltage = pcSimulated->GetVoltage(pcEditor->GetSimulation()->GetTime());
		if (isnan(fVoltage))
		{
			return TV_Unsettled;
		}
		pcFamily = pcFamilies->Get("LVC");
		return pcFamily->GetValue(fVoltage, pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL)->GetVcc());
	}
};


//////////////////////////////////////////////////////////////////////////
//
// The middle of the component's box, where clicking picks it.
//
//////////////////////////////////////////////////////////////////////////
static SFloat64Vec2 GetCentre(CComponentView* pcComponent)
{
	SFloat64Bounds	sBox;
	SFloat64Vec2	sCentre;

	AssertTrue(pcComponent->GetBoundingBox(&sBox));
	sCentre.Init((sBox.sMinimum.x + sBox.sMaximum.x) / 2, (sBox.sMinimum.y + sBox.sMaximum.y) / 2);
	return sCentre;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CInverterView* AddTestInverter(CCircuitView* pcCircuit, int32 x, int32 y)
{
	CInverterView*	pcInverter;

	pcInverter = NewMalloc<CInverterView>();
	pcInverter->Init(x, y, ROT_East, "", "LVC", false, 1, 1);
	pcCircuit->Add(pcInverter);
	return pcInverter;
}


//////////////////////////////////////////////////////////////////////////
//
// A ground wired to (-4, -2), where an inverter's input goes when it's at
// (-3, -2), and an output wire from (-1, -2), where its output goes.
//
//////////////////////////////////////////////////////////////////////////
static void AddGroundAndOutput(CCircuitView* pcCircuit)
{
	CGroundView*	pcGround;

	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcCircuit->Add(pcGround);
	pcCircuit->AddTraces(-8, -3, -4, -2);
	pcCircuit->AddTrace(-1, -2, 6, -2);
}


//////////////////////////////////////////////////////////////////////////
//
// Clicks select, shift clicks add, control shift clicks take away and a
// click on nothing clears.  A rectangle dragged left to right takes what's
// wholly in it; dragged right to left, what it touches.  The component
// under the pointer is hovered only while nothing is selected.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorSelection(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcA;
	CInverterView*		pcB;
	CTraceView*			pcTrace;
	CCircuitSelection*	pcSelection;
	SFloat64Vec2		sA;
	SFloat64Vec2		sB;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcA = AddTestInverter(pcMain, -3, -2);
	pcB = AddTestInverter(pcMain, -3, 3);
	pcTrace = pcMain->AddTrace(-1, -2, 6, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	pcSelection = sTest.pEditor->GetSelection();
	sA = GetCentre(pcA);
	sB = GetCentre(pcB);

	sTest.PointAt(sA.x, sA.y);
	AssertPointer(pcA, sTest.pEditor->GetHover());

	sTest.Click(sA.x, sA.y);
	AssertSize(1, pcSelection->NumComponents());
	AssertPointer(pcA, pcSelection->GetComponent(0));
	AssertSize(0, pcSelection->NumTraces());
	AssertNull(sTest.pEditor->GetHover());

	sTest.pEditor->SetModifiers(false, true);
	sTest.Click(sB.x, sB.y);
	AssertSize(2, pcSelection->NumComponents());
	AssertTrue(pcSelection->Contains(pcA));
	AssertTrue(pcSelection->Contains(pcB));

	sTest.pEditor->SetModifiers(true, true);
	sTest.Click(sA.x, sA.y);
	AssertSize(1, pcSelection->NumComponents());
	AssertPointer(pcB, pcSelection->GetComponent(0));

	sTest.pEditor->SetModifiers(false, false);
	sTest.Click(20.2, 20.2);
	AssertTrue(pcSelection->IsEmpty());

	sTest.Click(3, -2);
	AssertSize(0, pcSelection->NumComponents());
	AssertSize(1, pcSelection->NumTraces());
	AssertPointer(pcTrace, pcSelection->GetTrace(0));

	sTest.Drag(-10, -5, 0, 0);
	AssertSize(1, pcSelection->NumComponents());
	AssertPointer(pcA, pcSelection->GetComponent(0));
	AssertSize(0, pcSelection->NumTraces());

	sTest.Drag(-2, -3, 0, -1.5);
	AssertTrue(pcSelection->IsEmpty());

	sTest.Drag(0, -1.5, -2, -3);
	AssertSize(1, pcSelection->NumComponents());
	AssertPointer(pcA, pcSelection->GetComponent(0));
	AssertSize(1, pcSelection->NumTraces());
	AssertPointer(pcTrace, pcSelection->GetTrace(0));

	sTest.pEditor->StopEdit();
	AssertTrue(pcSelection->IsEmpty());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A placed inverter follows the pointer until the button is pressed, then
// is made in the running simulation and wired: its input on the ground's
// wire, its output driving the output wire high.  The simulation can't run
// while it's being placed.  Escape takes out a component being placed.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPlace(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CComponentView*		pcPlaced;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_Unsettled, sTest.GetLevel(3, -2));

	AssertFalse(sTest.pEditor->StartPlaceComponent("Inverter"));
	sTest.PointAt(10.3, 9.8);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Inverter"));
	AssertTrue(sTest.pEditor->IsEditing());
	AssertFalse(sTest.pEditor->CanRun());
	AssertSize(2, pcMain->NumComponents());
	pcPlaced = pcMain->GetComponent(1);
	AssertString("Inverter", pcPlaced->GetType());
	AssertInt(10, pcPlaced->GetPosition().x);
	AssertInt(10, pcPlaced->GetPosition().y);
	AssertInt(ROT_East, pcPlaced->GetRotation());
	AssertNull(pcPlaced->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));

	sTest.PointAt(-2.9, -2.2);
	AssertInt(-3, pcPlaced->GetPosition().x);
	AssertInt(-2, pcPlaced->GetPosition().y);
	sTest.Press(-2.9, -2.2);
	AssertFalse(sTest.pEditor->IsEditing());
	AssertNotNull(pcPlaced->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
	AssertTrue(sTest.pEditor->GetSelection()->IsEmpty());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	sTest.Release(-2.9, -2.2);
	AssertSize(2, pcMain->NumComponents());

	sTest.PointAt(20, 20);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Ground"));
	AssertSize(3, pcMain->NumComponents());
	sTest.pEditor->StopEdit();
	AssertSize(2, pcMain->NumComponents());
	AssertFalse(sTest.pEditor->IsEditing());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Dragging a selected inverter away with control held drags its wires
// with it: its input is routed back to the ground and its output wire,
// which ends on nothing, moves with it, so it stays wired up, and dragging
// it back too.
// It keeps the same component throughout (the simulation isn't remade)
// and the circuit's traces don't pile up.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMove(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CCircuitComponent*	pcComponent;
	SFloat64Vec2		sCentre;
	size				uiTraces;
	SInt32Vec2			sOldOut;

	sTest.Init();
	sOldOut.Init(3, -2);
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	pcComponent = pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	uiTraces = sTest.pEditor->GetSimulation()->GetCircuit()->NumTraces();

	sCentre = GetCentre(pcInverter);
	sTest.Click(sCentre.x, sCentre.y);
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcInverter));
	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x, sCentre.y + 10);
	AssertInt(-3, pcInverter->GetPosition().x);
	AssertInt(8, pcInverter->GetPosition().y);
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcInverter));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, 8));
	AssertNull(pcMain->GetTraceAt(sOldOut));
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcInverter));
	AssertSize(1, sTest.pEditor->GetSelection()->NumComponents());
	AssertSize(0, sTest.pEditor->GetSelection()->NumTraces());
	AssertPointer(pcComponent, pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));

	sTest.Drag(sCentre.x, sCentre.y + 10, sCentre.x, sCentre.y);
	AssertInt(-2, pcInverter->GetPosition().y);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));
	AssertPointer(pcComponent, pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
	AssertSize(uiTraces, sTest.pEditor->GetSimulation()->GetCircuit()->NumTraces());
	sTest.pEditor->SetModifiers(false, false);

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Two inverters fed from a ground's wire, one by a branch off the middle
// of it.  Moving that inverter with control held routes its input back to
// the ground's net and takes its output wire with it; the other inverter
// is untouched.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveFromJunction(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	CInverterView*		pcInverter;
	SFloat64Vec2		sCentre;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTrace(-8, -3, -8, 6);
	pcMain->AddTrace(-8, 0, -4, 0);
	pcMain->AddTrace(-8, 6, -4, 6);
	pcInverter = AddTestInverter(pcMain, -3, 0);
	AddTestInverter(pcMain, -3, 6);
	pcMain->AddTrace(-1, 0, 4, 0);
	pcMain->AddTrace(-1, 6, 4, 6);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(4, 0));
	AssertInt(TV_High, sTest.GetLevel(4, 6));

	sCentre = GetCentre(pcInverter);
	sTest.Click(sCentre.x, sCentre.y);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x + 12, sCentre.y - 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(9, pcInverter->GetPosition().x);
	AssertInt(-8, pcInverter->GetPosition().y);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(16, -8));
	AssertInt(TV_High, sTest.GetLevel(4, 6));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A ground wired down, across and down to an inverter's input.  Dragging
// the wire across down with control held stretches it: while it's dragged
// the circuit isn't changed; when it's dropped new wire joins its ends
// back to the wires they were on, so the inverter is still driven.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	size				uiTraces;
	SInt32Vec2			sPoint;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(0, -1, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTrace(0, -1, 0, 5);
	pcMain->AddTrace(0, 5, 10, 5);
	pcMain->AddTrace(10, 5, 10, 10);
	AddTestInverter(pcMain, 11, 10);
	pcMain->AddTrace(13, 10, 18, 10);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(15, 10));

	sTest.Click(5, 5);
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());
	uiTraces = pcMain->NumTraces();
	sTest.pEditor->SetModifiers(true, false);
	sTest.Press(5, 5);
	sTest.PointAt(5, 8);
	AssertTrue(sTest.pEditor->IsEditing());
	AssertSize(uiTraces, pcMain->NumTraces());
	sPoint.Init(5, 8);
	AssertNotNull(pcMain->GetTraceAt(sPoint));

	sTest.Release(5, 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertFalse(sTest.pEditor->IsEditing());
	sPoint.Init(5, 5);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(0, 7);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(10, 6);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());
	sPoint.Init(5, 8);
	AssertTrue(sTest.pEditor->GetSelection()->GetTrace(0)->Contains(sPoint));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(15, 10));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The trace a port view's first port is on, NULL if none.
//
//////////////////////////////////////////////////////////////////////////
static CTrace* GetPortTrace(SEditorTest* psTest, CComponentView* pcComponent, const char* szPort)
{
	return pcComponent->GetPortView(szPort)->GetPort(psTest->pEditor->GetViewPath(), psTest->pEditor->GetSimulation(), 0)->GetTrace();
}


//////////////////////////////////////////////////////////////////////////
//
// Pressed without being selected and dragged, an inverter is moved on its
// own and comes off its wires, which stay where they were: its ports are
// on no trace while it's dragged.  Dropped, it joins nothing, so its old
// output wire is undriven; dropped back where it was it's joined again.
// It keeps its component throughout.  A drag that ends where it started
// changes nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveDetached(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CCircuitComponent*	pcComponent;
	SFloat64Vec2		sCentre;
	size				uiTraces;
	size				uiSnapshots;
	SInt32Vec2			sOldOut;

	sTest.Init();
	sOldOut.Init(3, -2);
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	pcComponent = pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	uiTraces = pcMain->NumTraces();
	uiSnapshots = sTest.pEditor->GetUndoStack()->NumSnapshots();
	AssertNotNull(GetPortTrace(&sTest, pcInverter, "Output"));

	sCentre = GetCentre(pcInverter);
	AssertTrue(sTest.pEditor->GetSelection()->IsEmpty());
	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x, sCentre.y + 10);
	AssertTrue(sTest.pEditor->IsEditing());
	AssertInt(8, pcInverter->GetPosition().y);
	AssertNull(GetPortTrace(&sTest, pcInverter, "Input"));
	AssertNull(GetPortTrace(&sTest, pcInverter, "Output"));
	AssertSize(uiTraces, pcMain->NumTraces());
	AssertNotNull(pcMain->GetTraceAt(sOldOut));

	sTest.Release(sCentre.x, sCentre.y + 10);
	AssertFalse(sTest.pEditor->IsEditing());
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcInverter));
	AssertSize(1, sTest.pEditor->GetSelection()->NumComponents());
	AssertNotNull(pcMain->GetTraceAt(sOldOut));
	AssertSize(uiSnapshots + 1, sTest.pEditor->GetUndoStack()->NumSnapshots());
	sTest.Run();
	AssertInt(TV_Unsettled, sTest.GetLevel(3, -2));
	AssertPointer(pcComponent, pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));

	sTest.Drag(sCentre.x, sCentre.y + 10, sCentre.x, sCentre.y);
	AssertInt(-2, pcInverter->GetPosition().y);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	AssertPointer(pcComponent, pcInverter->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
	AssertSize(uiTraces, pcMain->NumTraces());

	uiSnapshots = sTest.pEditor->GetUndoStack()->NumSnapshots();
	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x + 6, sCentre.y + 4);
	AssertNull(GetPortTrace(&sTest, pcInverter, "Output"));
	sTest.PointAt(sCentre.x, sCentre.y);
	sTest.Release(sCentre.x, sCentre.y);
	AssertSize(uiSnapshots, sTest.pEditor->GetUndoStack()->NumSnapshots());
	AssertNotNull(GetPortTrace(&sTest, pcInverter, "Output"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The wire across of TestCircuitEditorMoveWire dragged down on its own:
// while it's dragged it's on no trace (drawn as disconnected) and its old
// neighbours stay as they were; dropped, it's on its own, and the
// inverter is undriven; dragged back it's joined again.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveDetachedWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	SInt32Vec2			sPoint;
	CTraceView*			pcAcross;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(0, -1, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTrace(0, -1, 0, 5);
	pcAcross = pcMain->AddTrace(0, 5, 10, 5);
	pcMain->AddTrace(10, 5, 10, 10);
	AddTestInverter(pcMain, 11, 10);
	pcMain->AddTrace(13, 10, 18, 10);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(15, 10));

	sTest.Click(5, 5);
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());
	sTest.Press(5, 5);
	sTest.PointAt(5, 8);
	AssertTrue(sTest.pEditor->IsEditing());
	sPoint.Init(5, 8);
	AssertTrue(pcAcross->Contains(sPoint));
	AssertNull(pcAcross->GetTraces(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
	AssertInt(TV_Low, sTest.GetLevel(0, 3));

	sTest.Release(5, 8);
	sTest.Run();
	AssertInt(TV_Unsettled, sTest.GetLevel(5, 8));
	AssertInt(TV_Low, sTest.GetLevel(0, 3));
	AssertFalse(sTest.GetLevel(15, 10) == TV_High);

	sTest.Drag(5, 8, 5, 5);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(15, 10));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Dragged with control held, an inverter's input lead is routed live to
// where its port is (a new wire, not yet simulated so drawn as
// disconnected) and its old lead is out of the circuit.  Brought back and
// dropped where it started, or the drag stopped, the circuit's wires are
// as they were, in the same order, and nothing can be undone.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedLive(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	SFloat64Vec2		sCentre;
	CArrayTraceViewPtr	apcBefore;
	CTraceView*			pcRoute;
	size				i;
	size				uiSnapshots;
	SInt32Vec2			sOldLead;

	sTest.Init();
	sOldLead.Init(-4, -3);
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	apcBefore.Init();
	for (i = 0; i < pcMain->NumTraces(); i++)
	{
		apcBefore.Add(pcMain->GetTrace(i));
	}
	AssertNotNull(pcMain->GetTraceAt(sOldLead));
	uiSnapshots = sTest.pEditor->GetUndoStack()->NumSnapshots();

	sCentre = GetCentre(pcInverter);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x, sCentre.y + 10);
	AssertInt(8, pcInverter->GetPosition().y);
	AssertNull(pcMain->GetTraceAt(sOldLead));
	pcRoute = pcMain->GetTraceAt(pcInverter->GetPortView("Input")->GetGridPosition());
	AssertNotNull(pcRoute);
	AssertTrue(apcBefore.Find(pcRoute) == ARRAY_ELEMENT_NOT_FOUND);
	AssertNull(pcRoute->GetTraces(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));

	sTest.PointAt(sCentre.x + 3, sCentre.y + 12);
	AssertNotNull(pcMain->GetTraceAt(pcInverter->GetPortView("Input")->GetGridPosition()));

	sTest.PointAt(sCentre.x, sCentre.y);
	sTest.Release(sCentre.x, sCentre.y);
	AssertSize(apcBefore.NumElements(), pcMain->NumTraces());
	for (i = 0; i < pcMain->NumTraces(); i++)
	{
		AssertPointer(apcBefore.GetPtr(i), pcMain->GetTrace(i));
	}
	AssertSize(uiSnapshots, sTest.pEditor->GetUndoStack()->NumSnapshots());

	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x + 8, sCentre.y + 5);
	AssertNull(pcMain->GetTraceAt(sOldLead));
	sTest.pEditor->StopEdit();
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(-2, pcInverter->GetPosition().y);
	AssertSize(apcBefore.NumElements(), pcMain->NumTraces());
	for (i = 0; i < pcMain->NumTraces(); i++)
	{
		AssertPointer(apcBefore.GetPtr(i), pcMain->GetTrace(i));
	}
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	apcBefore.Kill();

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An inverter whose output is wired round to its own input.  Dragged with
// control held, the loop between its ports moves with it rather than
// being left behind, and still joins them.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedLoop(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	SFloat64Vec2		sCentre;
	SInt32Vec2			sPoint;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcInverter = AddTestInverter(pcMain, -3, -2);
	pcMain->AddTrace(-1, -2, -1, 2);
	pcMain->AddTrace(-1, 2, -4, 2);
	pcMain->AddTrace(-4, 2, -4, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertPointer(GetPortTrace(&sTest, pcInverter, "Input"), GetPortTrace(&sTest, pcInverter, "Output"));

	sCentre = GetCentre(pcInverter);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x + 5, sCentre.y + 10);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(2, pcInverter->GetPosition().x);
	AssertInt(8, pcInverter->GetPosition().y);
	sPoint.Init(-1, 2);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(4, 12);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	AssertNotNull(GetPortTrace(&sTest, pcInverter, "Input"));
	AssertPointer(GetPortTrace(&sTest, pcInverter, "Input"), GetPortTrace(&sTest, pcInverter, "Output"));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The divider drawn and saved in LogiCim (Input/FlipFlopDivider.xml): a
// clock wired to a D flip flop's CP, a 3.3V supply wired to a junction
// that feeds both SD and RD, and QB wired round under the flip flop back
// to D.  Dragged with control held, SD's and RD's leads both go back to
// the supply's net; they're routed on that one net, so the flip flop is
// still held, clocked and dividing.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedSharedNet(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CComponentView*		pcFlipFlop;
	CComponentView*		pcPower;
	SFloat64Vec2		sCentre;

	sTest.Init(true);
	AssertTrue(sTest.pEditor->Load("Input" _FS_ "FlipFlopDivider.xml"));
	pcMain = sTest.pEditor->GetCircuit();
	pcFlipFlop = pcMain->GetComponent(1);
	pcPower = pcMain->GetComponent(2);
	AssertString("D Flip Flop", pcFlipFlop->GetType());
	AssertInt(-7, pcFlipFlop->GetPosition().x);
	AssertInt(2, pcFlipFlop->GetPosition().y);
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "SD"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "RD"));

	sCentre = GetCentre(pcFlipFlop);
	sTest.Click(sCentre.x, sCentre.y);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x + 10, sCentre.y - 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(3, pcFlipFlop->GetPosition().x);
	AssertInt(-6, pcFlipFlop->GetPosition().y);
	AssertNotNull(GetPortTrace(&sTest, pcFlipFlop, "SD"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "SD"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "RD"));
	AssertPointer(GetPortTrace(&sTest, pcFlipFlop, "QB"), GetPortTrace(&sTest, pcFlipFlop, "D"));
	AssertNotNull(GetPortTrace(&sTest, pcFlipFlop, "CP"));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An inverter's input on a junction: the ground's wire ends there and
// another goes on from it down to a second inverter.  Dragged with control
// held, the junction stays where it is and the input is routed back to
// it, so both inverters are still driven by the ground.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedJunction(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CInverterView*		pcOther;
	CGroundView*		pcGround;
	SFloat64Vec2		sCentre;
	SInt32Vec2			sPoint;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTraces(-8, -3, -4, -2);
	pcMain->AddTrace(-4, -2, -4, 4);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	pcOther = AddTestInverter(pcMain, -3, 4);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertNotNull(GetPortTrace(&sTest, pcInverter, "Input"));
	AssertPointer(GetPortTrace(&sTest, pcOther, "Input"), GetPortTrace(&sTest, pcInverter, "Input"));

	sCentre = GetCentre(pcInverter);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x + 6, sCentre.y - 8);
	AssertNotNull(pcMain->GetTraceAt(pcInverter->GetPortView("Input")->GetGridPosition()));
	sTest.Release(sCentre.x + 6, sCentre.y - 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(3, pcInverter->GetPosition().x);
	AssertInt(-10, pcInverter->GetPosition().y);

	sPoint.Init(-4, -2);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-4, 1);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	AssertNotNull(GetPortTrace(&sTest, pcInverter, "Input"));
	AssertPointer(GetPortTrace(&sTest, pcOther, "Input"), GetPortTrace(&sTest, pcInverter, "Input"));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The divider of Input/FlipFlopClose.xml, drawn in LogiCim with the
// clock's output right on the flip flop's CP, no wire between them.
// Dragged with control held, CP is routed back to the clock's output,
// and SD and RD to the supply.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedPortOnPort(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CComponentView*		pcClock;
	CComponentView*		pcFlipFlop;
	CComponentView*		pcPower;
	SFloat64Vec2		sCentre;

	sTest.Init(true);
	AssertTrue(sTest.pEditor->Load("Input" _FS_ "FlipFlopClose.xml"));
	pcMain = sTest.pEditor->GetCircuit();
	pcClock = pcMain->GetComponent(0);
	pcFlipFlop = pcMain->GetComponent(1);
	pcPower = pcMain->GetComponent(2);
	AssertTrue(pcClock->GetPortView("Output")->GetGridPosition() == pcFlipFlop->GetPortView("CP")->GetGridPosition());
	AssertNull(pcMain->GetTraceAt(pcFlipFlop->GetPortView("CP")->GetGridPosition()));
	AssertNotNull(GetPortTrace(&sTest, pcFlipFlop, "CP"));
	AssertPointer(GetPortTrace(&sTest, pcClock, "Output"), GetPortTrace(&sTest, pcFlipFlop, "CP"));

	sCentre = GetCentre(pcFlipFlop);
	sTest.Click(sCentre.x, sCentre.y);
	sTest.pEditor->SetModifiers(true, false);
	sTest.Press(sCentre.x, sCentre.y);
	sTest.PointAt(sCentre.x + 10, sCentre.y - 8);
	AssertNotNull(pcMain->GetTraceAt(pcFlipFlop->GetPortView("CP")->GetGridPosition()));
	sTest.Release(sCentre.x + 10, sCentre.y - 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(-2, pcFlipFlop->GetPosition().x);
	AssertInt(-9, pcFlipFlop->GetPosition().y);

	AssertNotNull(pcMain->GetTraceAt(pcFlipFlop->GetPortView("CP")->GetGridPosition()));
	AssertNotNull(pcMain->GetTraceAt(pcClock->GetPortView("Output")->GetGridPosition()));
	AssertNotNull(GetPortTrace(&sTest, pcFlipFlop, "CP"));
	AssertPointer(GetPortTrace(&sTest, pcClock, "Output"), GetPortTrace(&sTest, pcFlipFlop, "CP"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "SD"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "RD"));
	AssertPointer(GetPortTrace(&sTest, pcFlipFlop, "QB"), GetPortTrace(&sTest, pcFlipFlop, "D"));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Input/FlipFlopClose.xml with the flip flop and the wire to the right of
// it (on QB's loop round to D) selected and dragged with control held.
// The rest of the loop runs from QB and D into the moved wire, so it moves
// with them rather than being left behind, and the moved wire isn't
// stretched back to it: QB still drives D.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedWithWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CComponentView*		pcClock;
	CComponentView*		pcFlipFlop;
	CComponentView*		pcPower;
	SFloat64Vec2		sCentre;
	SInt32Vec2			sPoint;
	size				uiTraces;

	sTest.Init(true);
	AssertTrue(sTest.pEditor->Load("Input" _FS_ "FlipFlopClose.xml"));
	pcMain = sTest.pEditor->GetCircuit();
	pcClock = pcMain->GetComponent(0);
	pcFlipFlop = pcMain->GetComponent(1);
	pcPower = pcMain->GetComponent(2);
	AssertPointer(GetPortTrace(&sTest, pcFlipFlop, "QB"), GetPortTrace(&sTest, pcFlipFlop, "D"));
	uiTraces = pcMain->NumTraces();

	sCentre = GetCentre(pcFlipFlop);
	sTest.Click(sCentre.x, sCentre.y);
	sTest.pEditor->SetModifiers(false, true);
	sTest.Click(-6, 2);
	sTest.pEditor->SetModifiers(false, false);
	AssertSize(1, sTest.pEditor->GetSelection()->NumComponents());
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());

	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x + 10, sCentre.y - 8);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(-2, pcFlipFlop->GetPosition().x);
	AssertInt(-9, pcFlipFlop->GetPosition().y);

	sPoint.Init(-6, 2);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-18, 2);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(4, -6);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-8, -6);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	AssertNotNull(GetPortTrace(&sTest, pcFlipFlop, "D"));
	AssertPointer(GetPortTrace(&sTest, pcFlipFlop, "QB"), GetPortTrace(&sTest, pcFlipFlop, "D"));
	AssertPointer(GetPortTrace(&sTest, pcClock, "Output"), GetPortTrace(&sTest, pcFlipFlop, "CP"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "SD"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), GetPortTrace(&sTest, pcFlipFlop, "RD"));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Input/DanglingWire.xml: a supply wired across and up a vertical wire to
// a wire that goes off to the right and ends on nothing.  The vertical
// wire dragged with control held takes the dangling wire with it, rather
// than leaving it where it was and stretching back to its corner: the
// corner just moves, and no wire is made from where it was.  Only its
// bottom end stretches back, to the supply's wire, so it's all still on
// the supply's net.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorMoveConnectedDanglingWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CComponentView*		pcPower;
	SInt32Vec2			sPoint;
	CTraceView*			pcMoved;

	sTest.Init(true);
	AssertTrue(sTest.pEditor->Load("Input" _FS_ "DanglingWire.xml"));
	pcMain = sTest.pEditor->GetCircuit();
	pcPower = pcMain->GetComponent(0);

	sTest.Click(-17, 3);
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());
	sTest.pEditor->SetModifiers(true, false);
	sTest.Drag(-17, 3, -11, -1);
	sTest.pEditor->SetModifiers(false, false);

	sPoint.Init(-15, 2);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-17, -1);
	AssertNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-11, 0);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	sPoint.Init(-9, -2);
	pcMoved = pcMain->GetTraceAt(sPoint);
	AssertNotNull(pcMoved);
	sPoint.Init(-17, 3);
	AssertNotNull(pcMain->GetTraceAt(sPoint));
	AssertNotNull(GetPortTrace(&sTest, pcPower, "Power"));
	AssertPointer(GetPortTrace(&sTest, pcPower, "Power"), pcMoved->GetTrace(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation(), 0));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// With shift held a press on a component that isn't selected drags a
// selection rectangle, adding to the selection, rather than moving it.
// Dragged right to left it takes the component it touches.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorShiftPressSelects(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	SFloat64Vec2		sCentre;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));

	sCentre = GetCentre(pcInverter);
	sTest.pEditor->SetModifiers(false, true);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x - 10, sCentre.y - 10);
	sTest.pEditor->SetModifiers(false, false);
	AssertInt(-3, pcInverter->GetPosition().x);
	AssertInt(-2, pcInverter->GetPosition().y);
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcInverter));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Turning the inverter under the pointer turns it about the pointer, its
// wires following, and turns later placements too.  Deleting it takes its
// component out of the simulation and leaves the output undriven; deleting
// a selected wire takes it out of the circuit.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorRotateAndDelete(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CCircuit*			pcCircuit;
	size				uiIntegratedCircuits;
	SInt32Vec2			sOutPoint;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	pcCircuit = sTest.pEditor->GetSimulation()->GetCircuit();
	uiIntegratedCircuits = pcCircuit->NumIntegratedCircuits();
	sOutPoint.Init(6, -2);

	sTest.PointAt(-1, -2);
	AssertPointer(pcInverter, sTest.pEditor->GetHover());
	sTest.pEditor->RotateRight();
	AssertInt(ROT_South, pcInverter->GetRotation());
	AssertInt(-1, pcInverter->GetPosition().x);
	AssertInt(-4, pcInverter->GetPosition().y);
	AssertInt(ROT_South, sTest.pEditor->GetCreationRotation());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(-1, 5));

	sTest.pEditor->RotateLeft();
	AssertInt(ROT_East, pcInverter->GetRotation());
	AssertInt(-3, pcInverter->GetPosition().x);
	AssertInt(-2, pcInverter->GetPosition().y);
	AssertInt(ROT_East, sTest.pEditor->GetCreationRotation());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));

	sTest.PointAt(-2, -2);
	AssertPointer(pcInverter, sTest.pEditor->GetHover());
	AssertTrue(sTest.pEditor->Delete());
	AssertSize(1, pcMain->NumComponents());
	AssertSize(uiIntegratedCircuits - 1, pcCircuit->NumIntegratedCircuits());
	AssertNull(sTest.pEditor->GetHover());
	sTest.Run();
	AssertInt(TV_Unsettled, sTest.GetLevel(6, -2));

	sTest.Click(6, -2);
	AssertTrue(sTest.pEditor->GetSelection()->NumTraces() > 0);
	AssertTrue(sTest.pEditor->GetSelection()->GetTrace(0)->Contains(sOutPoint));
	AssertTrue(sTest.pEditor->Delete());
	AssertNull(pcMain->GetTraceAt(sOutPoint));
	AssertTrue(sTest.pEditor->GetSelection()->IsEmpty());
	AssertFalse(sTest.pEditor->Delete());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Flipping the inverter under the pointer mirrors it about the pointer,
// its wires following so it still drives its output: left to right turns
// it to face the other way, top to bottom mirrors it facing the same way.
// Later placements are flipped too, and flipping one while it's placed
// flips it.  Undo takes a flip back, with new components' flip.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorFlip(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CComponentView*		pcPlaced;
	SInt32Vec2			sOutput;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcMain = pcEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));
	AssertFalse(pcEditor->IsCreationMirrored());

	sTest.PointAt(-3, -2);
	AssertPointer(pcInverter, pcEditor->GetHover());
	pcEditor->FlipHorizontally();
	AssertInt(ROT_West, pcInverter->GetRotation());
	AssertTrue(pcInverter->IsMirrored());
	AssertInt(-3, pcInverter->GetPosition().x);
	AssertInt(-2, pcInverter->GetPosition().y);
	AssertInt(ROT_West, pcEditor->GetCreationRotation());
	AssertTrue(pcEditor->IsCreationMirrored());
	AssertGridPosition(-2, -2, pcInverter->GetPortView("Input"));
	sOutput = pcInverter->GetPortView("Output")->GetGridPosition();
	AssertInt(-5, sOutput.x);
	AssertInt(-2, sOutput.y);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(sOutput.x, sOutput.y));

	//Flipping back puts it as it was.
	pcEditor->FlipHorizontally();
	AssertInt(ROT_East, pcInverter->GetRotation());
	AssertFalse(pcInverter->IsMirrored());
	AssertInt(ROT_East, pcEditor->GetCreationRotation());
	AssertFalse(pcEditor->IsCreationMirrored());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));

	pcEditor->FlipVertically();
	AssertInt(ROT_East, pcInverter->GetRotation());
	AssertTrue(pcInverter->IsMirrored());
	AssertInt(-3, pcInverter->GetPosition().x);
	AssertInt(-2, pcInverter->GetPosition().y);
	AssertInt(ROT_East, pcEditor->GetCreationRotation());
	AssertTrue(pcEditor->IsCreationMirrored());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));

	//Placed mirrored; turned while placed, then flipped top to bottom, it faces North.
	sTest.PointAt(10, 10);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	pcEditor->RotateRight();
	pcEditor->FlipVertically();
	sTest.Click(10, 10);
	AssertSize(3, pcMain->NumComponents());
	pcPlaced = pcMain->GetComponent(2);
	AssertInt(ROT_North, pcPlaced->GetRotation());
	AssertFalse(pcPlaced->IsMirrored());
	AssertInt(ROT_North, pcEditor->GetCreationRotation());
	AssertFalse(pcEditor->IsCreationMirrored());

	//Undoing the placement and then the flip.
	AssertTrue(pcEditor->Undo());
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertInt(ROT_East, pcEditor->GetCreationRotation());
	AssertTrue(pcEditor->IsCreationMirrored());
	AssertTrue(pcEditor->GetCircuit()->GetComponent(1)->IsMirrored());
	AssertTrue(pcEditor->Undo());
	AssertFalse(pcEditor->GetCircuit()->GetComponent(1)->IsMirrored());
	AssertTrue(pcEditor->Redo());
	AssertTrue(pcEditor->GetCircuit()->GetComponent(1)->IsMirrored());
	AssertInt(ROT_East, pcEditor->GetCircuit()->GetComponent(1)->GetRotation());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A saved project loads with the same circuits, the same circuit being
// edited, the placement rotation and flip and its simulation as it was.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorSaveLoad(void)
{
	SEditorTest			sSaved;
	Ptr<CCircuitEditor>	pLoaded;
	CCircuitView*		pcMain;
	CFileUtil			cFileUtil;
	CXMLWriter			cSavedText;
	CXMLWriter			cLoadedText;
	SLogConfig			sLogConfig;

	sSaved.Init();
	pcMain = sSaved.pEditor->AddCircuit("Main");
	sSaved.pEditor->AddCircuit("Other");
	AddGroundAndOutput(pcMain);
	AssertTrue(sSaved.pEditor->Simulate("Main"));
	sSaved.PointAt(-3, -2);
	sSaved.pEditor->RotateRight();
	sSaved.pEditor->RotateLeft();
	sSaved.pEditor->RotateLeft();
	sSaved.pEditor->RotateRight();
	sSaved.pEditor->RotateRight();
	AssertTrue(sSaved.pEditor->StartPlaceComponent("Inverter"));
	sSaved.pEditor->RotateLeft();
	sSaved.Click(-3, -2);
	sSaved.Run();
	AssertInt(TV_High, sSaved.GetLevel(3, -2));
	AssertInt(ROT_East, sSaved.pEditor->GetCreationRotation());
	sSaved.PointAt(30, 30);
	sSaved.pEditor->RotateRight();
	sSaved.pEditor->FlipVertically();

	cFileUtil.MakeDir("Output");
	AssertTrue(sSaved.pEditor->Save("Output" _FS_ "Editor.xml"));

	pLoaded = OTMallocHeldByRoot<CCircuitEditor>(&sSaved.cFamilies, Ptr<CCircuitFonts>());
	AssertTrue(pLoaded->Load("Output" _FS_ "Editor.xml"));
	AssertString("Main", pLoaded->GetCircuit()->GetTypeName());
	AssertSize(2, pLoaded->GetCircuits()->NumCircuits());
	AssertInt(ROT_North, pLoaded->GetCreationRotation());
	AssertTrue(pLoaded->IsCreationMirrored());
	AssertInt(TV_High, SEditorTest::GetEditorLevel(&pLoaded, &sSaved.cFamilies, 3, -2));
	AssertLong(sSaved.pEditor->GetSimulation()->GetTime(), pLoaded->GetSimulation()->GetTime());

	cSavedText.Init();
	sSaved.pEditor->GetCircuits()->SaveXML(&cSavedText);
	cLoadedText.Init();
	pLoaded->GetCircuits()->SaveXML(&cLoadedText);
	AssertString(cSavedText.GetText(), cLoadedText.GetText());
	cLoadedText.Kill();
	cSavedText.Kill();

	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(pLoaded->Load("Output" _FS_ "Missing.xml"));
	gcLogger.SetConfig(&sLogConfig);
	AssertString("Main", pLoaded->GetCircuit()->GetTypeName());

	ORoot()->Remove(pLoaded);
	pLoaded = NULL;
	sSaved.Kill();
	cFileUtil.Delete("Output" _FS_ "Editor.xml");
	cFileUtil.RemoveDir("Output");
}


//////////////////////////////////////////////////////////////////////////
//
// An "Inverter" subcircuit: its In pin through an inverter to its Out
// pin.
//
//////////////////////////////////////////////////////////////////////////
static void AddEditorInverterSubcircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts)
{
	CCircuitView*	pcCircuit;
	CPinView*		pcPin;

	pcCircuit = pcEditor->AddCircuit("Inverter");
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(-8, 3, ROT_East, "In", "LVC", false, 1, RADIX_Binary, pcFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, 0, false, false);
	pcCircuit->Add(pcPin);
	pcCircuit->AddTrace(-8, 3, -4, 3);
	AddTestInverter(pcCircuit, -3, 3);
	pcCircuit->AddTrace(-1, 3, 3, 3);
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(3, 3, ROT_West, "Out", "LVC", false, 1, RADIX_Binary, pcFonts);
	pcPin->SetSubcircuitAppearance(PA_Right, PAN_Centre, 0, false, false);
	pcCircuit->Add(pcPin);
}


//////////////////////////////////////////////////////////////////////////
//
// A placed instance of a subcircuit gets a path, an instance simulation
// and its subcircuit's components; deleting it takes them all away.  A
// circuit can't hold itself.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorSubcircuit(void)
{
	SEditorTest					sTest;
	CCircuitView*				pcMain;
	CSubcircuitInstanceView*	pcInstance;
	CCircuitSimulation*			pcSimulation;
	size						uiPaths;
	size						uiIntegratedCircuits;
	SFloat64Vec2				sCentre;
	SLogConfig					sLogConfig;

	sTest.Init(true);
	AddEditorInverterSubcircuit(&sTest.pEditor, &sTest.pFonts);
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));
	pcSimulation = sTest.pEditor->GetSimulation();
	uiPaths = sTest.pEditor->GetCircuits()->GetViewPaths()->NumViewPaths();
	uiIntegratedCircuits = pcSimulation->GetCircuit()->NumIntegratedCircuits();

	sTest.PointAt(0, 0);
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(sTest.pEditor->StartPlaceSubcircuit("Main"));
	AssertFalse(sTest.pEditor->StartPlaceSubcircuit("Missing"));
	gcLogger.SetConfig(&sLogConfig);
	AssertTrue(sTest.pEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(5, 5);
	AssertSize(1, pcMain->NumComponents());
	pcInstance = (CSubcircuitInstanceView*)pcMain->GetComponent(0);
	AssertString("Inverter", pcInstance->GetTypeName());
	AssertSize(uiPaths + 1, sTest.pEditor->GetCircuits()->GetViewPaths()->NumViewPaths());
	AssertSize(1, pcSimulation->NumInstanceSimulations());
	AssertSize(uiIntegratedCircuits + 1, pcSimulation->GetCircuit()->NumIntegratedCircuits());
	AssertNotNull(pcInstance->GetComponent(sTest.pEditor->GetViewPath(), pcSimulation));

	sTest.pEditor->StopEdit();
	sCentre = GetCentre(pcInstance);
	sTest.PointAt(sCentre.x, sCentre.y);
	AssertPointer(pcInstance, sTest.pEditor->GetHover());
	AssertTrue(sTest.pEditor->Delete());
	AssertSize(0, pcMain->NumComponents());
	AssertSize(uiPaths, sTest.pEditor->GetCircuits()->GetViewPaths()->NumViewPaths());
	AssertSize(0, pcSimulation->NumInstanceSimulations());
	AssertSize(uiIntegratedCircuits, pcSimulation->GetCircuit()->NumIntegratedCircuits());
	AssertSize(0, pcSimulation->GetCircuit()->NumPassives());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An instance follows its subcircuit's pins while it's simulated: a pin
// deleted, placed or changed inside it changes the instance's pins, port
// views and simulated ports, those of the pins left alone staying on
// their traces.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorInstancePins(void)
{
	SEditorTest					sTest;
	CCircuitView*				pcMain;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	CCircuitSimulation*			pcSimulation;
	CViewPath*					pcTopPath;
	CSubcircuitInstance*		pcSimulated;
	CTracePort*					pcInPort;
	CComponentView*				pcPin;
	CComponentProperties		cProperties;
	CChars						szName;

	sTest.Init(true);
	AddEditorInverterSubcircuit(&sTest.pEditor, &sTest.pFonts);
	pcInverter = sTest.pEditor->GetCircuits()->Get("Inverter");
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.PointAt(0, 0);
	AssertTrue(sTest.pEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(5, 5);
	sTest.pEditor->StopEdit();
	pcInstance = (CSubcircuitInstanceView*)pcMain->GetComponent(0);
	pcSimulation = sTest.pEditor->GetSimulation();
	pcTopPath = sTest.pEditor->GetViewPath();
	pcSimulated = (CSubcircuitInstance*)pcInstance->GetComponent(pcTopPath, pcSimulation);
	AssertNotNull(pcSimulated);
	AssertSize(2, pcInstance->NumPins());
	AssertSize(2, pcInstance->NumPortViews());
	AssertSize(2, pcSimulated->NumNamedPins());
	pcInPort = pcSimulated->GetTracePorts("In")->GetPtr(0);
	AssertFalse(pcInstance->PinsChanged());

	//Deleting the Out pin from inside the instance takes it off the instance.
	AssertTrue(sTest.pEditor->EnterInstance(pcInstance));
	AssertString("Out", pcInverter->GetComponent(2)->GetName());
	sTest.pEditor->SelectOnly(pcInverter->GetComponent(2));
	AssertTrue(sTest.pEditor->Delete());
	AssertPointer(pcSimulated, pcInstance->GetComponent(pcTopPath, pcSimulation));
	AssertFalse(pcInstance->PinsChanged());
	AssertSize(1, pcInstance->NumPins());
	AssertString("In", pcInstance->GetPin((size)0)->pcPin->GetName());
	AssertSize(1, pcInstance->NumPortViews());
	AssertSize(1, pcInstance->GetPortView((size)0)->NumPorts(pcTopPath, pcSimulation));
	AssertSize(1, pcSimulated->NumNamedPins());
	AssertTrue(pcSimulated->HasTracePorts("In"));
	AssertFalse(pcSimulated->HasTracePorts("Out"));
	AssertPointer(pcInPort, pcSimulated->GetTracePorts("In")->GetPtr(0));
	AssertPointer(pcInPort, pcInstance->GetPortView((size)0)->GetPort(pcTopPath, pcSimulation, 0));

	//A pin placed inside is added.
	sTest.PointAt(10, 10);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Pin"));
	sTest.Click(10, 10);
	sTest.pEditor->StopEdit();
	pcPin = pcInverter->GetComponent(pcInverter->NumComponents() - 1);
	AssertString("Pin", pcPin->GetType());
	szName.Init(pcPin->GetName());
	AssertSize(2, pcInstance->NumPins());
	AssertSize(2, pcInstance->NumPortViews());
	AssertSize(2, pcSimulated->NumNamedPins());
	AssertTrue(pcSimulated->HasTracePorts(szName.Text()));
	AssertSize(1, pcSimulated->GetTracePorts(szName.Text())->NumElements());
	AssertNotNull(pcInstance->GetPin(szName.Text()));
	AssertSize(1, pcInstance->GetPin(szName.Text())->pcPortView->NumPorts(pcTopPath, pcSimulation));
	AssertPointer(pcInPort, pcSimulated->GetTracePorts("In")->GetPtr(0));

	//Renaming it and making it wider gives it new ports.
	cProperties.Init();
	sTest.pEditor->GetProperties(pcPin, &cProperties);
	AssertTrue(cProperties.SetValue("name", "Q"));
	AssertTrue(cProperties.SetValue("bitWidth", "4"));
	pcPin = sTest.pEditor->SetProperties(pcPin, &cProperties, pcPin->GetRotation(), pcPin->IsMirrored());
	cProperties.Kill();
	AssertNotNull(pcPin);
	AssertSize(2, pcInstance->NumPins());
	AssertSize(2, pcSimulated->NumNamedPins());
	AssertFalse(pcSimulated->HasTracePorts(szName.Text()));
	AssertNull(pcInstance->GetPin(szName.Text()));
	AssertTrue(pcSimulated->HasTracePorts("Q"));
	AssertSize(4, pcSimulated->GetTracePorts("Q")->NumElements());
	AssertNotNull(pcInstance->GetPin("Q"));
	AssertSize(4, pcInstance->GetPin("Q")->pcPortView->NumPorts(pcTopPath, pcSimulation));
	AssertPointer(pcInPort, pcSimulated->GetTracePorts("In")->GetPtr(0));
	szName.Kill();

	//Leaving, the instance still works in its own circuit.
	AssertTrue(sTest.pEditor->LeaveInstance());
	AssertSize(2, pcInstance->NumPins());
	AssertTrue(sTest.pEditor->Delete());
	AssertSize(0, pcMain->NumComponents());
	AssertSize(0, pcSimulation->NumInstanceSimulations());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The trace the instance's pin is on in the simulation edited.
//
//////////////////////////////////////////////////////////////////////////
static CTrace* GetPinTrace(SEditorTest* psTest, CSubcircuitInstanceView* pcInstance, const char* szPin)
{
	return pcInstance->GetPin(szPin)->pcPortView->GetPort(psTest->pEditor->GetViewPath(), psTest->pEditor->GetSimulation(), 0)->GetTrace();
}


//////////////////////////////////////////////////////////////////////////
//
// Renaming a subcircuit renames its instances, laid out again for the
// new name, their wires routed to where their pins have gone; they keep
// their simulated ports and the simulation runs on.  An empty name,
// another circuit's and a circuit that isn't there are refused, saying
// why; its own name changes nothing.  Undo and redo take it back and
// forward; the top circuit renamed renames the simulation; a saved
// project keeps the new name.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorRenameCircuit(void)
{
	SEditorTest					sTest;
	CCircuitEditor*				pcEditor;
	CCircuitViews*				pcCircuits;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	CCircuitSimulation*			pcSimulation;
	CSubcircuitInstance*		pcSimulated;
	CTracePort*					pcInPort;
	SInt32Vec2					sInPosition;
	SInt32Vec2					sOutPosition;
	SInt32Bounds				sBox;
	CComponentView*				pcDriver;
	CComponentView*				pcLoad;
	CChars						szReason;
	CChars						szText;
	size						uiSnapshots;
	SLogConfig					sLogConfig;
	Ptr<CCircuitEditor>			pLoaded;
	CFileUtil					cFileUtil;

	sTest.Init(true);
	pcEditor = &sTest.pEditor;
	AddEditorInverterSubcircuit(pcEditor, &sTest.pFonts);
	pcEditor->AddCircuit("Main");
	AssertTrue(pcEditor->Simulate("Main"));
	sTest.PointAt(0, 0);
	AssertTrue(pcEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(5, 5);
	pcEditor->StopEdit();
	pcCircuits = pcEditor->GetCircuits();
	pcInverter = pcCircuits->Get("Inverter");
	pcInstance = (CSubcircuitInstanceView*)pcEditor->GetCircuit()->GetComponent(0);

	//An inverter drives the instance's In from well to its left, a wire across and up; Out drives one well to its right.
	sInPosition = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	sOutPosition = pcInstance->GetPin("Out")->pcPortView->GetGridPosition();
	pcDriver = AddTestInverter(pcEditor->GetCircuit(), sInPosition.x - 30, sInPosition.y + 4);
	pcEditor->GetCircuit()->AddTrace(sInPosition.x - 28, sInPosition.y + 4, sInPosition.x - 20, sInPosition.y + 4);
	pcEditor->GetCircuit()->AddTrace(sInPosition.x - 20, sInPosition.y + 4, sInPosition.x - 20, sInPosition.y);
	pcEditor->GetCircuit()->AddTrace(sInPosition.x - 20, sInPosition.y, sInPosition.x, sInPosition.y);
	pcLoad = AddTestInverter(pcEditor->GetCircuit(), sOutPosition.x + 31, sOutPosition.y);
	pcEditor->GetCircuit()->AddTrace(sOutPosition.x, sOutPosition.y, sOutPosition.x + 30, sOutPosition.y);
	AssertTrue(pcEditor->Simulate("Main"));
	pcEditor->PushUndo(false);
	pcSimulation = pcEditor->GetSimulation();
	AssertNotNull(GetPinTrace(&sTest, pcInstance, "In"));
	AssertPointer(GetPortTrace(&sTest, pcDriver, "Output"), GetPinTrace(&sTest, pcInstance, "In"));
	AssertPointer(GetPortTrace(&sTest, pcLoad, "Input"), GetPinTrace(&sTest, pcInstance, "Out"));
	pcSimulated = (CSubcircuitInstance*)pcInstance->GetComponent(pcEditor->GetViewPath(), pcSimulation);
	pcInPort = pcSimulated->GetTracePorts("In")->GetPtr(0);
	sBox = pcInstance->GetLayout()->sBox;
	uiSnapshots = pcEditor->GetUndoStack()->NumSnapshots();

	//What won't do, and why.
	szReason.Init();
	AssertFalse(pcCircuits->CanRename("Inverter", "", &szReason));
	AssertString("A subcircuit needs a name.", szReason.Text());
	szReason.Clear();
	AssertFalse(pcCircuits->CanRename("Inverter", "Main", &szReason));
	AssertString("There is already a subcircuit called Main.", szReason.Text());
	szReason.Clear();
	AssertFalse(pcCircuits->CanRename("Missing", "Other", &szReason));
	AssertString("There is no subcircuit called Missing.", szReason.Text());
	szReason.Clear();
	AssertTrue(pcCircuits->CanRename("Inverter", "Inverter", &szReason));
	AssertTrue(pcCircuits->CanRename("Inverter", "Not Gate", &szReason));
	AssertString("", szReason.Text());
	szReason.Kill();
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(pcEditor->RenameCircuit("Inverter", ""));
	AssertFalse(pcEditor->RenameCircuit("Inverter", "Main"));
	AssertFalse(pcEditor->RenameCircuit("Missing", "Other"));
	gcLogger.SetConfig(&sLogConfig);
	AssertTrue(pcEditor->RenameCircuit("Inverter", "Inverter"));
	AssertSize(uiSnapshots, pcEditor->GetUndoStack()->NumSnapshots());

	//Renamed, with its instance, laid out again wider for its longer name: its pins move, and its wires are routed to
	//them, so it's still driven and still drives.  Its simulated ports are as they were.
	AssertTrue(pcEditor->RenameCircuit("Inverter", "A Much Longer Not Gate"));
	AssertSize(uiSnapshots + 1, pcEditor->GetUndoStack()->NumSnapshots());
	AssertPointer(pcInverter, pcCircuits->Get("A Much Longer Not Gate"));
	AssertNull(pcCircuits->Get("Inverter"));
	AssertString("A Much Longer Not Gate", pcInstance->GetTypeName());
	AssertTrue(pcInstance->GetLayout()->sBox.sMaximum.x - pcInstance->GetLayout()->sBox.sMinimum.x > sBox.sMaximum.x - sBox.sMinimum.x);
	AssertFalse(sInPosition == pcInstance->GetPin("In")->pcPortView->GetGridPosition());
	AssertFalse(sOutPosition == pcInstance->GetPin("Out")->pcPortView->GetGridPosition());
	AssertNotNull(pcEditor->GetCircuit()->GetTraceAt(pcInstance->GetPin("In")->pcPortView->GetGridPosition()));
	AssertNull(pcEditor->GetCircuit()->GetTraceAt(sInPosition));
	AssertNull(pcEditor->GetCircuit()->GetTraceAt(sOutPosition));
	AssertNotNull(GetPinTrace(&sTest, pcInstance, "In"));
	AssertPointer(GetPortTrace(&sTest, pcDriver, "Output"), GetPinTrace(&sTest, pcInstance, "In"));
	AssertPointer(GetPortTrace(&sTest, pcLoad, "Input"), GetPinTrace(&sTest, pcInstance, "Out"));
	AssertPointer(pcSimulation, pcEditor->GetSimulation());
	AssertPointer(pcSimulated, pcInstance->GetComponent(pcEditor->GetViewPath(), pcSimulation));
	AssertPointer(pcInPort, pcSimulated->GetTracePorts("In")->GetPtr(0));
	AssertPointer(pcInPort, pcInstance->GetPin("In")->pcPortView->GetPort(pcEditor->GetViewPath(), pcSimulation, 0));
	AssertString("Main", pcSimulation->GetName());
	szText.Init();
	pcInstance->AppendDescription(&szText);
	AssertTrue(szText.Contains("A Much Longer Not Gate"));
	szText.Kill();
	AssertTrue(pcEditor->StartPlaceSubcircuit("A Much Longer Not Gate"));
	pcEditor->StopEdit();

	//Undo and redo; the views are made again, so they're looked up afresh.
	AssertTrue(pcEditor->Undo());
	pcCircuits = pcEditor->GetCircuits();
	AssertNotNull(pcCircuits->Get("Inverter"));
	AssertNull(pcCircuits->Get("A Much Longer Not Gate"));
	pcInstance = (CSubcircuitInstanceView*)pcEditor->GetCircuit()->GetComponent(0);
	AssertString("Inverter", pcInstance->GetTypeName());
	AssertTrue(sInPosition == pcInstance->GetPin("In")->pcPortView->GetGridPosition());
	AssertTrue(sBox.sMinimum == pcInstance->GetLayout()->sBox.sMinimum);
	AssertTrue(sBox.sMaximum == pcInstance->GetLayout()->sBox.sMaximum);
	AssertNotNull(pcEditor->GetCircuit()->GetTraceAt(sInPosition));
	AssertTrue(pcEditor->Redo());
	pcCircuits = pcEditor->GetCircuits();
	AssertNotNull(pcCircuits->Get("A Much Longer Not Gate"));
	AssertString("A Much Longer Not Gate", ((CSubcircuitInstanceView*)pcEditor->GetCircuit()->GetComponent(0))->GetTypeName());

	//Undoing the rename of the circuit edited goes back to it by its old name; redoing, by its new one.
	AssertTrue(pcEditor->Simulate("A Much Longer Not Gate"));
	AssertTrue(pcEditor->RenameCircuit("A Much Longer Not Gate", "Short"));
	AssertString("Short", pcEditor->GetCircuit()->GetTypeName());
	AssertTrue(pcEditor->Undo());
	AssertString("A Much Longer Not Gate", pcEditor->GetCircuit()->GetTypeName());
	AssertTrue(pcEditor->Redo());
	AssertString("Short", pcEditor->GetCircuit()->GetTypeName());
	AssertTrue(pcEditor->Undo());
	AssertTrue(pcEditor->Simulate("Main"));

	//The top circuit renamed renames its simulation.
	AssertTrue(pcEditor->RenameCircuit("Main", "Top"));
	AssertString("Top", pcEditor->GetTopCircuit()->GetTypeName());
	AssertString("Top", pcEditor->GetSimulation()->GetName());

	//Saved and loaded, the names are the new ones.
	cFileUtil.MakeDir("Output");
	AssertTrue(pcEditor->Save("Output" _FS_ "Renamed.xml"));
	pLoaded = OTMallocHeldByRoot<CCircuitEditor>(&sTest.cFamilies, Ptr<CCircuitFonts>());
	AssertTrue(pLoaded->Load("Output" _FS_ "Renamed.xml"));
	AssertString("Top", pLoaded->GetCircuit()->GetTypeName());
	AssertNotNull(pLoaded->GetCircuits()->Get("A Much Longer Not Gate"));
	AssertNull(pLoaded->GetCircuits()->Get("Inverter"));
	AssertString("A Much Longer Not Gate", ((CSubcircuitInstanceView*)pLoaded->GetCircuit()->GetComponent(0))->GetTypeName());
	ORoot()->Remove(pLoaded);
	pLoaded = NULL;
	cFileUtil.Delete("Output" _FS_ "Renamed.xml");
	cFileUtil.RemoveDir("Output");

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A new circuit is a change made in it, edited: the project is changed,
// undo takes it away, the editor back where it was before, and redo
// brings it back.  An empty name and another circuit's are refused,
// changing nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorNewCircuit(void)
{
	SEditorTest		sTest;
	CCircuitEditor*	pcEditor;
	size			uiSnapshots;
	size			uiCircuits;
	SLogConfig		sLogConfig;

	sTest.Init(true);
	pcEditor = &sTest.pEditor;
	pcEditor->AddCircuit("Main");
	AssertTrue(pcEditor->Simulate("Main"));
	uiSnapshots = pcEditor->GetUndoStack()->NumSnapshots();
	uiCircuits = pcEditor->GetCircuits()->NumCircuits();

	AssertNotNull(pcEditor->NewCircuit("Spare"));
	AssertSize(uiCircuits + 1, pcEditor->GetCircuits()->NumCircuits());
	AssertSize(uiSnapshots + 1, pcEditor->GetUndoStack()->NumSnapshots());
	AssertString("Spare", pcEditor->GetCircuit()->GetTypeName());

	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertNull(pcEditor->NewCircuit("Spare"));
	AssertNull(pcEditor->NewCircuit(""));
	gcLogger.SetConfig(&sLogConfig);
	AssertSize(uiCircuits + 1, pcEditor->GetCircuits()->NumCircuits());
	AssertSize(uiSnapshots + 1, pcEditor->GetUndoStack()->NumSnapshots());

	AssertTrue(pcEditor->Undo());
	AssertNull(pcEditor->GetCircuits()->Get("Spare"));
	AssertString("Main", pcEditor->GetCircuit()->GetTypeName());
	AssertTrue(pcEditor->Redo());
	AssertNotNull(pcEditor->GetCircuits()->Get("Spare"));
	AssertString("Spare", pcEditor->GetCircuit()->GetTypeName());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Entering an instance edits its subcircuit as it's simulated inside the
// instance, its path saved with the editor so undo comes back to it;
// leaving it goes back with the instance selected.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorEnterInstance(void)
{
	SEditorTest					sTest;
	CCircuitView*				pcMain;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	CCircuitSimulation*			pcSimulation;
	CViewPath*					pcTopPath;
	SFloat64Vec2				sCentre;
	size						uiSnapshots;
	SCircuitPlace				sPlace;

	sTest.Init(true);
	AddEditorInverterSubcircuit(&sTest.pEditor, &sTest.pFonts);
	pcInverter = sTest.pEditor->GetCircuits()->Get("Inverter");
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.PointAt(0, 0);
	AssertTrue(sTest.pEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(5, 5);
	sTest.pEditor->StopEdit();
	pcInstance = (CSubcircuitInstanceView*)pcMain->GetComponent(0);
	pcSimulation = sTest.pEditor->GetSimulation();
	pcTopPath = sTest.pEditor->GetViewPath();
	sCentre = GetCentre(pcInstance);
	AssertPointer(pcInstance, sTest.pEditor->GetComponentAt(sCentre));
	AssertFalse(sTest.pEditor->EnterInstance(NULL));
	AssertFalse(sTest.pEditor->LeaveInstance());

	AssertTrue(sTest.pEditor->EnterInstance(pcInstance));
	AssertTrue(sTest.pEditor->IsInInstance());
	AssertPointer(pcInverter, sTest.pEditor->GetCircuit());
	AssertPointer(pcMain, sTest.pEditor->GetTopCircuit());
	AssertPointer(pcSimulation, sTest.pEditor->GetSimulation());
	AssertPointer(pcInstance, (CSubcircuitInstanceView*)sTest.pEditor->GetViewPath()->GetLast());
	AssertPointer(pcTopPath, sTest.pEditor->GetViewPath()->GetPrevious());
	AssertNotNull(pcInverter->GetComponent(2)->GetComponent(sTest.pEditor->GetViewPath(), pcSimulation));

	//A selection change inside, then undoing it, stays inside.
	sTest.pEditor->SelectOnly(pcInverter->GetComponent(2));
	AssertTrue(sTest.pEditor->Undo(true));
	AssertTrue(sTest.pEditor->IsInInstance());
	AssertString("Inverter", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertString("Main", sTest.pEditor->GetTopCircuit()->GetTypeName());

	AssertTrue(sTest.pEditor->LeaveInstance());
	AssertFalse(sTest.pEditor->IsInInstance());
	AssertString("Main", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertSize(1, sTest.pEditor->GetSelection()->NumComponents());
	AssertString("Subcircuit", sTest.pEditor->GetSelection()->GetComponent(0)->GetType());

	//A path entered in one go: its text is the instance's index (its name too, if it's written); a path that isn't
	//there changes nothing; moving isn't a change to undo.  (Undo above loaded the project again, so the circuits are
	//found by name.)
	uiSnapshots = sTest.pEditor->GetUndoStack()->NumSnapshots();
	AssertTrue(sTest.pEditor->EnterInstancePath("0"));
	AssertString("Inverter", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertString("Main", sTest.pEditor->GetTopCircuit()->GetTypeName());
	AssertFalse(sTest.pEditor->EnterInstancePath("1"));
	AssertFalse(sTest.pEditor->EnterInstancePath("0/0"));
	AssertFalse(sTest.pEditor->EnterInstancePath("x"));
	AssertString("Inverter", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertTrue(sTest.pEditor->EnterInstancePath(""));
	AssertFalse(sTest.pEditor->IsInInstance());
	AssertString("Main", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertSize(uiSnapshots, sTest.pEditor->GetUndoStack()->NumSnapshots());

	//An edit inside the instance, then moving out: the undo is said to be inside, and undoing it goes back in.
	AssertTrue(sTest.pEditor->EnterInstancePath("0"));
	sTest.pEditor->SelectOnly(sTest.pEditor->GetCircuit()->GetComponent(2));
	sTest.pEditor->Delete();
	AssertTrue(sTest.pEditor->EnterInstancePath(""));
	sPlace.Init();
	AssertTrue(sTest.pEditor->GetUndoPlace(false, false, &sPlace));
	AssertString("Main", sPlace.szCircuit.Text());
	AssertTrue(sPlace.szPath.Text()[0] == '0');
	AssertTrue(sTest.pEditor->Undo());
	AssertTrue(sTest.pEditor->IsInInstance());
	AssertString("Inverter", sTest.pEditor->GetCircuit()->GetTypeName());
	AssertTrue(sTest.pEditor->GetUndoPlace(true, false, &sPlace));
	AssertTrue(sPlace.szPath.Text()[0] == '0');
	sPlace.Kill();

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An application's tabs are saved and loaded with the project, but undo
// leaves them as they are, and setting them isn't a change.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorTabs(void)
{
	SEditorTest			sTest;
	CArrayCircuitPlace	asTabs;
	SCircuitPlace*		psTab;
	CFileUtil			cFileUtil;
	CTextFile			cFile;
	size				uiSnapshots;

	sTest.Init(true);
	AddEditorInverterSubcircuit(&sTest.pEditor, &sTest.pFonts);
	sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertSize(0, sTest.pEditor->GetTabs()->NumElements());

	asTabs.Init();
	psTab = asTabs.Add();
	psTab->Init("Main", NULL);
	psTab->sPosition.Init(12.5, -3);
	psTab->fZoom = 2;
	psTab = asTabs.Add();
	psTab->Init("Main", "0/1");
	uiSnapshots = sTest.pEditor->GetUndoStack()->NumSnapshots();
	sTest.pEditor->SetTabs(&asTabs, 1);
	AssertSize(uiSnapshots, sTest.pEditor->GetUndoStack()->NumSnapshots());
	ClearCircuitPlaces(&asTabs);
	asTabs.Kill();
	AssertSize(2, sTest.pEditor->GetTabs()->NumElements());
	AssertSize(1, sTest.pEditor->GetActiveTab());

	cFileUtil.MakeDir("Output");
	AssertTrue(sTest.pEditor->Save("Output" _FS_ "Tabs.xml"));
	cFile.Init();
	AssertTrue(cFile.Read("Output" _FS_ "Tabs.xml"));
	AssertTrue(strstr(cFile.Text(), "activeTab=\"1\"") != NULL);
	AssertTrue(strstr(cFile.Text(), "<Tab circuit=\"Main\" x=\"12.5\" y=\"-3\" zoom=\"2\"/>") != NULL);
	AssertTrue(strstr(cFile.Text(), "<Tab circuit=\"Main\" path=\"0/1\" x=\"0\" y=\"0\" zoom=\"0\"/>") != NULL);
	cFile.Kill();

	//Undo keeps the tabs as they are now; loading the file brings back its own.
	AssertTrue(sTest.pEditor->Simulate("Inverter"));
	sTest.pEditor->SelectOnly(sTest.pEditor->GetCircuit()->GetComponent(0));
	AssertTrue(sTest.pEditor->Delete());
	sTest.pEditor->SetTabs(sTest.pEditor->GetTabs(), 0);
	AssertSize(2, sTest.pEditor->GetTabs()->NumElements());
	AssertTrue(sTest.pEditor->Undo(true));
	AssertSize(2, sTest.pEditor->GetTabs()->NumElements());
	AssertSize(0, sTest.pEditor->GetActiveTab());
	AssertTrue(sTest.pEditor->Load("Output" _FS_ "Tabs.xml"));
	AssertSize(2, sTest.pEditor->GetTabs()->NumElements());
	AssertSize(1, sTest.pEditor->GetActiveTab());
	AssertString("0/1", sTest.pEditor->GetTabs()->Get(1)->szPath.Text());
	AssertTrue(sTest.pEditor->GetTabs()->Get(0)->fZoom == 2);
	cFileUtil.Delete("Output" _FS_ "Tabs.xml");

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertTraceLine(int32 x0, int32 y0, int32 x1, int32 y1, CArrayTraceLine* pasLines, size uiIndex)
{
	STraceLine*	psLine;

	psLine = pasLines->Get(uiIndex);
	AssertInt(x0, psLine->sStart.x);
	AssertInt(y0, psLine->sStart.y);
	AssertInt(x1, psLine->sEnd.x);
	AssertInt(y1, psLine->sEnd.y);
}


//////////////////////////////////////////////////////////////////////////
//
// Lines along each other that overlap or meet end to end merge; a T is
// split where its stem ends; lines that cross aren't; a port splits the
// line it's on.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorTraceLines(void)
{
	CArrayTraceLine		asLines;
	CArrayInt32Vec2		asEnds;
	CArrayInt32Vec2		asPorts;
	SInt32Vec2			sPoint;

	asLines.Init();
	asLines.Add()->Init(0, 0, 5, 0);
	asLines.Add()->Init(9, 0, 5, 0);
	asLines.Add()->Init(2, 3, 2, 7);
	asLines.Add()->Init(2, 5, 2, 9);
	asLines.Add()->Init(4, 4, 4, 4);
	MergeTraceLines(&asLines);
	AssertSize(2, asLines.NumElements());
	AssertTraceLine(0, 0, 9, 0, &asLines, 0);
	AssertTraceLine(2, 3, 2, 9, &asLines, 1);
	asLines.Kill();

	asLines.Init();
	asEnds.Init();
	asPorts.Init();
	asLines.Add()->Init(0, 0, 10, 0);
	asLines.Add()->Init(5, 0, 5, 5);
	asLines.Add()->Init(20, 0, 30, 0);
	asLines.Add()->Init(25, -5, 25, 5);
	sPoint.Init(5, 5);
	asEnds.Add(&sPoint);
	sPoint.Init(5, 0);
	asEnds.Add(&sPoint);
	sPoint.Init(25, -5);
	asEnds.Add(&sPoint);
	sPoint.Init(25, 5);
	asEnds.Add(&sPoint);
	sPoint.Init(28, 0);
	asPorts.Add(&sPoint);
	SplitTraceLines(&asLines, &asEnds, &asPorts);
	AssertSize(6, asLines.NumElements());
	AssertTraceLine(0, 0, 5, 0, &asLines, 0);
	AssertTraceLine(5, 0, 5, 5, &asLines, 1);
	AssertTraceLine(20, 0, 28, 0, &asLines, 2);
	AssertTraceLine(25, -5, 25, 5, &asLines, 3);
	AssertTraceLine(5, 0, 10, 0, &asLines, 4);
	AssertTraceLine(28, 0, 30, 0, &asLines, 5);
	asPorts.Kill();
	asEnds.Kill();
	asLines.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A ground wired to an inverter.  A wire pulled out of the inverter's
// output is wired live.  A wire pulled on from a wire's end merges with
// it; one pulled
// from the middle of a wire makes a T on its net.  Deleting the hovered
// stem of the T leaves the wire it was on whole again.  A click on a wire
// selects it.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPullWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	SInt32Vec2			sConnection;
	SInt32Vec2			sPoint;
	CTraceView*			pcTrace;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTraces(-8, -3, -4, -2);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));

	sTest.PointAt(-1, -2);
	AssertTrue(sTest.pEditor->GetHoverConnection(&sConnection));
	AssertInt(-1, sConnection.x);
	AssertInt(-2, sConnection.y);
	AssertNull(sTest.pEditor->GetHoverTrace());
	sTest.Press(-1, -2);
	sTest.PointAt(3, -2);
	AssertTrue(sTest.pEditor->IsEditing());
	sTest.PointAt(6, -2);
	sTest.Release(6, -2);
	AssertSize(3, pcMain->NumTraces());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	AssertTrue(sTest.pEditor->GetSelection()->IsEmpty());

	sTest.PointAt(6, -2);
	AssertTrue(sTest.pEditor->GetHoverConnection(&sConnection));
	AssertNull(sTest.pEditor->GetHoverTrace());
	sTest.Drag(6, -2, 10, -2);
	AssertSize(3, pcMain->NumTraces());
	sPoint.Init(8, -2);
	pcTrace = pcMain->GetTraceAt(sPoint);
	AssertInt(-1, pcTrace->GetStart().x);
	AssertInt(10, pcTrace->GetEnd().x);

	sTest.PointAt(3, -2);
	AssertNotNull(sTest.pEditor->GetHoverTrace());
	sTest.Drag(3, -2, 3, 4);
	AssertSize(5, pcMain->NumTraces());
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, 4));
	AssertInt(TV_High, sTest.GetLevel(8, -2));

	sTest.PointAt(3, 2);
	AssertNotNull(sTest.pEditor->GetHoverTrace());
	AssertTrue(sTest.pEditor->Delete());
	AssertSize(3, pcMain->NumTraces());
	pcTrace = pcMain->GetTraceAt(sPoint);
	AssertInt(-1, pcTrace->GetStart().x);
	AssertInt(10, pcTrace->GetEnd().x);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(8, -2));

	sTest.Click(8, -2);
	AssertSize(1, sTest.pEditor->GetSelection()->NumTraces());
	AssertPointer(pcTrace, sTest.pEditor->GetSelection()->GetTrace(0));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A wire pulled from the ground's port and released on the inverter's
// input is routed around a box in the way, not drawn as pulled through it,
// and wires them up.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorRouteWire(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	CLabelView*			pcLabel;
	SFloat64Bounds		sBox;
	SInt32Vec2			sPoint;
	size				i;
	int32				x;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcMain->Add(pcGround);
	AddTestInverter(pcMain, -3, -2);
	pcMain->AddTrace(-1, -2, 6, -2);
	sBox.Init(SFloat64Vec2(-1, -1), SFloat64Vec2(1, 1));
	pcLabel = NewMalloc<CLabelView>();
	pcLabel->Init(-6, -3, ROT_East, "", TA_Left, false, true, true, &sBox);
	pcMain->Add(pcLabel);
	AssertTrue(sTest.pEditor->Simulate("Main"));

	sTest.Press(-8, -3);
	sTest.PointAt(-4, -3);
	sTest.PointAt(-4, -2);
	sTest.Release(-4, -2);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	for (x = -7; x <= -5; x++)
	{
		sPoint.Init(x, -3);
		for (i = 0; i < pcMain->NumTraces(); i++)
		{
			AssertFalse(pcMain->GetTrace(i)->Contains(sPoint));
		}
	}

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every component in the libraries can be placed, every component that can
// be placed (but a subcircuit instance) is in exactly one library, and the
// filter finds components by every word, in any case, of their names,
// descriptions, keywords and libraries.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorComponentLibraries(void)
{
	Ptr<CCircuitFonts>		pFonts;
	CCircuitView			cCircuit;
	SComponentLibrary*		psLibrary;
	SComponentLibrary*		psLogic;
	SComponentLibraryEntry*	psEntry;
	CComponentView*			pcView;
	size					i;
	size					j;
	size					k;
	int						iFound;
	int						iFoundParts;
	const char*				szXMLName;

	ObjectsInit();
	pFonts = LoadTestCircuitFonts();
	cCircuit.Init();

	for (i = 0; i < NumComponentLibraries(); i++)
	{
		psLibrary = GetComponentLibrary(i);
		AssertTrue(psLibrary->uiNumEntries > 0);
		for (j = 0; j < psLibrary->uiNumEntries; j++)
		{
			psEntry = &psLibrary->asEntries[j];
			pcView = NewPlacedComponentView(psEntry->szXMLName, 0, 0, ROT_East, &cCircuit, &pFonts);
			AssertNotNull(pcView);
			AssertTrue(strncmp(psEntry->szXMLName, pcView->GetXMLName(), strlen(pcView->GetXMLName())) == 0);
			SafeKill(pcView);
		}
	}
	AssertNull(GetComponentLibrary(NumComponentLibraries()));

	//A chip is given a reference; anything else isn't.
	pcView = NewPlacedComponentView("Logic74Package:04", 0, 0, ROT_East, &cCircuit, &pFonts);
	AssertString("U1", pcView->GetName());
	SafeKill(pcView);
	pcView = NewPlacedComponentView("DTypeFlipFlop", 0, 0, ROT_East, &cCircuit, &pFonts);
	AssertString("U1", pcView->GetName());
	SafeKill(pcView);
	pcView = NewPlacedComponentView("Ground", 0, 0, ROT_East, &cCircuit, &pFonts);
	AssertString("", pcView->GetName());
	SafeKill(pcView);

	for (k = 0; k < NumComponentViewTypes(); k++)
	{
		szXMLName = GetComponentViewXMLName(k);
		if (StringCompare(szXMLName, "Subcircuit") == 0)
		{
			continue;
		}
		//A 74 series view is in the chooser once for each part ("Logic74Package:00") and anything else once.
		iFound = 0;
		iFoundParts = 0;
		for (i = 0; i < NumComponentLibraries(); i++)
		{
			psLibrary = GetComponentLibrary(i);
			for (j = 0; j < psLibrary->uiNumEntries; j++)
			{
				if (StringCompare(psLibrary->asEntries[j].szXMLName, szXMLName) == 0)
				{
					iFound++;
				}
				else if ((strncmp(psLibrary->asEntries[j].szXMLName, szXMLName, strlen(szXMLName)) == 0) && (psLibrary->asEntries[j].szXMLName[strlen(szXMLName)] == PLACED_PART_SEPARATOR))
				{
					iFoundParts++;
				}
			}
		}
		if (iFoundParts > 0)
		{
			AssertInt(0, iFound);
		}
		else
		{
			AssertInt(1, iFound);
		}
	}

	psLogic = GetComponentLibrary(0);
	AssertString("Generic Logic", psLogic->szName);
	AssertString("74' Series", GetComponentLibrary(1)->szName);
	AssertString("Logic74Package:00", GetComponentLibrary(1)->asEntries[0].szXMLName);
	AssertString("74LVC00", GetComponentLibrary(1)->asEntries[0].szName);
	AssertString("Logic74Unit:00", GetComponentLibrary(1)->asEntries[1].szXMLName);
	AssertString("74LVC00 Unit", GetComponentLibrary(1)->asEntries[1].szName);
	AssertString("Memory", GetComponentLibrary(2)->szName);
	AssertString("Sources", GetComponentLibrary(3)->szName);
	AssertSize(3, GetComponentLibrary(3)->uiNumEntries);
	AssertString("Power", GetComponentLibrary(4)->szName);
	AssertString("PositivePower", GetComponentLibrary(4)->asEntries[0].szXMLName);
	AssertString("Ground", GetComponentLibrary(4)->asEntries[1].szXMLName);
	AssertString("AndGate", psLogic->asEntries[0].szXMLName);
	AssertTrue(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], ""));
	AssertTrue(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "  "));
	AssertTrue(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "and"));
	AssertTrue(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "AND gate"));
	AssertTrue(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "generic high"));
	AssertFalse(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "and clock"));
	AssertFalse(ComponentMatchesFilter(psLogic, &psLogic->asEntries[0], "xor"));
	AssertTrue(TextMatchesFilter("Inverter", "VERT"));
	AssertFalse(TextMatchesFilter("Inverter", "Inverters"));
	AssertFalse(TextMatchesFilter(NULL, "a"));

	cCircuit.Kill();
	KillTestCircuitFonts(&pFonts);
	pFonts = NULL;
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// Placing a unit of a part placed as its units goes straight on to placing
// its next unit, under the pointer, until the part's last is placed.
// Stopping the edit while placing a unit stops there.  Deleting a unit
// deletes all its part's units.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPlaceUnits(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CLogic74UnitView*		pcUnit;
	int						i;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));

	sTest.PointAt(0, 0);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Logic74Unit:04"));
	for (i = 0; i < 6; i++)
	{
		AssertTrue(sTest.pEditor->IsEditing());
		AssertSize(i + 1, pcMain->NumComponents());
		sTest.Click(6 * i, 0);
	}
	AssertFalse(sTest.pEditor->IsEditing());
	AssertSize(6, pcMain->NumComponents());
	for (i = 0; i < 6; i++)
	{
		pcUnit = (CLogic74UnitView*)pcMain->GetComponent(i);
		AssertString("Logic74Unit", pcUnit->GetXMLName());
		AssertString("04", pcUnit->GetPartType());
		AssertChar((char)('A' + i), pcUnit->GetUnitLetter());
		AssertInt(6 * i, pcUnit->GetPosition().x);
		AssertNotNull(pcUnit->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
	}

	//Stopped while placing the second unit: only the first is placed.
	sTest.PointAt(0, 10);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Logic74Unit:04"));
	sTest.Click(0, 10);
	AssertTrue(sTest.pEditor->IsEditing());
	AssertSize(8, pcMain->NumComponents());
	sTest.pEditor->StopEdit();
	AssertFalse(sTest.pEditor->IsEditing());
	AssertSize(7, pcMain->NumComponents());

	//A component of one isn't followed by anything.
	sTest.PointAt(0, 20);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Inverter"));
	sTest.Click(0, 20);
	AssertFalse(sTest.pEditor->IsEditing());
	AssertSize(8, pcMain->NumComponents());

	//The units are named as one part, the next part's as another and the inverter as a third.
	AssertString("U1", pcMain->GetComponent(0)->GetName());
	AssertString("U1", pcMain->GetComponent(5)->GetName());
	AssertString("U2", pcMain->GetComponent(6)->GetName());
	AssertString("U3", pcMain->GetComponent(7)->GetName());

	//Deleting one unit deletes only that unit.
	sTest.pEditor->StopEdit();
	sTest.PointAt(12, 0);
	AssertTrue(sTest.pEditor->GetHover() == pcMain->GetComponent(2));
	AssertTrue(sTest.pEditor->Delete());
	AssertSize(7, pcMain->NumComponents());
	AssertChar('B', ((CLogic74UnitView*)pcMain->GetComponent(1))->GetUnitLetter());
	AssertChar('D', ((CLogic74UnitView*)pcMain->GetComponent(2))->GetUnitLetter());
	AssertString("U1", pcMain->GetComponent(4)->GetName());
	AssertString("U2", pcMain->GetComponent(5)->GetName());
	AssertString("Inverter", pcMain->GetComponent(6)->GetXMLName());

	//A NAND part's four units, each a NAND gate.
	sTest.pEditor->StopEdit();
	sTest.PointAt(0, 30);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Logic74Unit:00"));
	for (i = 0; i < 4; i++)
	{
		AssertTrue(sTest.pEditor->IsEditing());
		sTest.Click(8 * i, 30);
	}
	AssertFalse(sTest.pEditor->IsEditing());
	AssertSize(11, pcMain->NumComponents());
	pcUnit = (CLogic74UnitView*)pcMain->GetComponent(10);
	AssertChar('D', pcUnit->GetUnitLetter());
	AssertString("U4", pcUnit->GetName());
	AssertString("NAND Gate", ((CIntegratedCircuit*)pcUnit->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()))->GetType());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every component in the libraries placed into a running simulation, as
// the tester places them from its component chooser, with nothing set up
// for them beforehand (a W65C816 once crashed as its instructions hadn't
// been made), starts, runs and is drawn.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPlaceEveryComponent(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CComponentView*			pcView;
	CCircuitColours			cColours;
	CFileUtil				cFileUtil;
	SComponentLibrary*		psLibrary;
	size					i;
	size					j;
	size					k;
	int32					x;

	sTest.Init(true);
	cColours.InitLogicim();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));

	x = 0;
	for (i = 0; i < NumComponentLibraries(); i++)
	{
		psLibrary = GetComponentLibrary(i);
		for (j = 0; j < psLibrary->uiNumEntries; j++)
		{
			sTest.PointAt(x, 0);
			AssertTrue(sTest.pEditor->StartPlaceComponent(psLibrary->asEntries[j].szXMLName));
			sTest.Click(x, 0);
			for (k = 0; (k < 26) && sTest.pEditor->IsEditing(); k++)
			{
				//A part placed as its units goes on to its next unit.
				x += 6;
				sTest.Click(x, 0);
			}
			AssertFalse(sTest.pEditor->IsEditing());
			pcView = pcMain->GetComponent(pcMain->NumComponents() - 1);
			AssertTrue(strncmp(psLibrary->asEntries[j].szXMLName, pcView->GetXMLName(), strlen(pcView->GetXMLName())) == 0);
			if (pcView->MakesComponent())
			{
				AssertNotNull(pcView->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
			}
			sTest.pEditor->GetSimulation()->RunToTime(100000);
			x += 60;
		}
	}
	sTest.pEditor->GetSimulation()->RunToTime(1000000);
	cFileUtil.MakeDir("Output");
	AssertTrue(RenderCircuitPNG(pcMain, &cColours, 400, 400, 0.2, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation(), false, "Output" _FS_ "PlacedComponents.png", &sTest.pFonts));

	cFileUtil.Delete("Output" _FS_ "PlacedComponents.png");
	cFileUtil.RemoveDir("Output");
	cColours.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pointer moved to a pixel on a canvas showing the circuit through the
// viewport, as CCircuitCanvas::MovedOver passes it to the editor.
//
//////////////////////////////////////////////////////////////////////////
static void PointAtPixel(SEditorTest* psTest, CCircuitViewport* pcViewport, int32 x, int32 y)
{
	SFloat64Vec2	sScreen;
	SFloat64Vec2	sGrid;

	sScreen.Init(x, y);
	pcViewport->ScreenToGrid(&sGrid, &sScreen);
	psTest->pEditor->PointerMoved(sGrid);
}


//////////////////////////////////////////////////////////////////////////
//
// The editor painted through the viewport into an image as the circuit
// canvas paints it (see CCircuitPainter::InitImage), and the box around
// the pixels of its hover colour that aren't blended with anything.  False
// if there are none.
//
//////////////////////////////////////////////////////////////////////////
static bool GetPaintedHoverBox(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, CCircuitColours* pcColours, SInt32Bounds* psBox)
{
	Ptr<CImage>			pImage;
	Ptr<CGeometryMap>	pMap;
	Ptr<CSpriteMap>		pSprites;
	CCircuitPainter		cPainter;
	SInt32Vec2			sSize;
	uint8*				puiPixel;
	uint8				uiRed;
	uint8				uiGreen;
	uint8				uiBlue;
	int32				x;
	int32				y;

	sSize = pcViewport->GetSize();
	pImage = OPMalloc<CImage>(sSize.x, sSize.y, PT_uint8, IMAGE_DIFFUSE_RED, IMAGE_DIFFUSE_GREEN, IMAGE_DIFFUSE_BLUE, CHANNEL_STOP);
	pMap = OPMalloc<CGeometryMap>();
	pSprites = OPMalloc<CSpriteMap>();

	cPainter.InitImage(pImage, pcViewport, &pMap, &pSprites, pcColours, NULL, pcEditor->GetViewPath(), pcEditor->GetSimulation());
	pcEditor->Paint(&cPainter);
	AssertTrue(cPainter.BlitImage());
	cPainter.Kill();

	uiRed = (uint8)Get8BitRedColour(pcColours->msPortHover);
	uiGreen = (uint8)Get8BitGreenColour(pcColours->msPortHover);
	uiBlue = (uint8)Get8BitBlueColour(pcColours->msPortHover);
	psBox->Init();
	for (y = 0; y < sSize.y; y++)
	{
		for (x = 0; x < sSize.x; x++)
		{
			puiPixel = &((uint8*)pImage->GetData())[(x + y * sSize.x) * 3];
			if ((puiPixel[0] == uiRed) && (puiPixel[1] == uiGreen) && (puiPixel[2] == uiBlue))
			{
				psBox->Include(x, y);
			}
		}
	}
	return psBox->bHasBounds;
}


//////////////////////////////////////////////////////////////////////////
//
// Zoomed in on a canvas whose middle isn't on a pixel, with the view
// scrolled, the pointer anywhere within a little under half a grid unit
// of a port, either side of it, hovers that port and the hover ring is
// painted centred on it.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPortHover(void)
{
	SEditorTest			sTest;
	CCircuitView*		pcMain;
	CInverterView*		pcInverter;
	CPortView*			pcPort;
	CCircuitViewport	cViewport;
	CCircuitColours		cColours;
	SInt32Vec2			sPort;
	SInt32Vec2			sHover;
	SFloat64Vec2		sGrid;
	SFloat64Vec2		sScreen;
	SInt32Bounds		sBox;
	float64				fNear;
	size				i;
	int					iDX;
	int					iDY;

	sTest.Init();
	cColours.InitLogicim();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));

	cViewport.Init(401, 301);
	cViewport.SetZoom(4);
	cViewport.SetPosition(37, -23);
	fNear = 0.4 * cViewport.GetPixelsPerGrid();

	AssertSize(2, pcInverter->NumPortViews());
	for (i = 0; i < pcInverter->NumPortViews(); i++)
	{
		pcPort = pcInverter->GetPortView(i);
		sPort = pcPort->GetGridPosition();
		sGrid.Init(sPort.x, sPort.y);
		cViewport.GridToScreen(&sScreen, &sGrid);

		for (iDY = -1; iDY <= 1; iDY++)
		{
			for (iDX = -1; iDX <= 1; iDX++)
			{
				PointAtPixel(&sTest, &cViewport, (int32)floor(sScreen.x + iDX * fNear + 0.5), (int32)floor(sScreen.y + iDY * fNear + 0.5));
				AssertTrue(sTest.pEditor->GetHoverConnection(&sHover));
				AssertInt(sPort.x, sHover.x);
				AssertInt(sPort.y, sHover.y);
			}
		}

		PointAtPixel(&sTest, &cViewport, (int32)floor(sScreen.x + 0.5), (int32)floor(sScreen.y + 0.5));
		AssertTrue(GetPaintedHoverBox(&sTest.pEditor, &cViewport, &cColours, &sBox));
		AssertDouble(sScreen.x, (sBox.sMinimum.x + sBox.sMaximum.x) / 2.0, 0);
		AssertDouble(sScreen.y, (sBox.sMinimum.y + sBox.sMaximum.y) / 2.0, 0);
	}

	cViewport.Kill();
	cColours.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pointer aimed at a point in grid space on a canvas showing the
// circuit through the viewport: the pixel nearest it, as the canvas passes
// it to the editor.
//
//////////////////////////////////////////////////////////////////////////
static SFloat64Vec2 AimAt(CCircuitViewport* pcViewport, float64 x, float64 y)
{
	SFloat64Vec2	sGrid;
	SFloat64Vec2	sScreen;

	sGrid.Init(x, y);
	pcViewport->GridToScreen(&sScreen, &sGrid);
	sScreen.Init(floor(sScreen.x + 0.5), floor(sScreen.y + 0.5));
	pcViewport->ScreenToGrid(&sGrid, &sScreen);
	return sGrid;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void MoveOnCanvas(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, float64 x, float64 y)
{
	pcEditor->PointerMoved(AimAt(pcViewport, x, y));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void PressOnCanvas(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, float64 x, float64 y)
{
	MoveOnCanvas(pcEditor, pcViewport, x, y);
	pcEditor->ButtonPressed(AimAt(pcViewport, x, y));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void ReleaseOnCanvas(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, float64 x, float64 y)
{
	MoveOnCanvas(pcEditor, pcViewport, x, y);
	pcEditor->ButtonReleased(AimAt(pcViewport, x, y));
}


//////////////////////////////////////////////////////////////////////////
//
// A drag through each of the points in turn, as a wire is drawn: pressed
// on the first, released on the last.
//
//////////////////////////////////////////////////////////////////////////
static void DragOnCanvas(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, SInt32Vec2* asPoints, size uiNumPoints)
{
	size	i;

	PressOnCanvas(pcEditor, pcViewport, asPoints[0].x, asPoints[0].y);
	for (i = 1; i < uiNumPoints; i++)
	{
		MoveOnCanvas(pcEditor, pcViewport, asPoints[i].x, asPoints[i].y);
	}
	ReleaseOnCanvas(pcEditor, pcViewport, asPoints[uiNumPoints - 1].x, asPoints[uiNumPoints - 1].y);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed as from the component chooser: the pointer on the canvas at the
// grid point, the component picked, and a click to put it down.
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* PlaceOnCanvas(CCircuitEditor* pcEditor, CCircuitViewport* pcViewport, const char* szXMLName, int32 x, int32 y)
{
	CCircuitView*	pcCircuit;

	pcCircuit = pcEditor->GetCircuit();
	MoveOnCanvas(pcEditor, pcViewport, x, y);
	AssertTrue(pcEditor->StartPlaceComponent(szXMLName));
	PressOnCanvas(pcEditor, pcViewport, x, y);
	ReleaseOnCanvas(pcEditor, pcViewport, x, y);
	AssertFalse(pcEditor->IsEditing());
	return pcCircuit->GetComponent(pcCircuit->NumComponents() - 1);
}


//////////////////////////////////////////////////////////////////////////
//
// The simulation running on, as the tester's tick runs it; it can't while
// an edit is in progress.
//
//////////////////////////////////////////////////////////////////////////
static void RunOnCanvas(CCircuitEditor* pcEditor, int64 iTimeForward)
{
	AssertTrue(pcEditor->CanRun());
	pcEditor->GetSimulation()->RunToTime(iTimeForward);
}


//////////////////////////////////////////////////////////////////////////
//
// The simulated port of a component's port view.
//
//////////////////////////////////////////////////////////////////////////
static CLogicPort* GetSimulatedPort(CCircuitEditor* pcEditor, CComponentView* pcComponent, const char* szPortName)
{
	CPortView*	pcPortView;
	CPort*		pcPort;

	pcPortView = pcComponent->GetPortView(szPortName);
	AssertNotNull(pcPortView);
	AssertSize(1, pcPortView->NumPorts(pcEditor->GetViewPath(), pcEditor->GetSimulation()));
	pcPort = pcPortView->GetPort(pcEditor->GetViewPath(), pcEditor->GetSimulation(), 0);
	AssertTrue(pcPort->IsLogicPort());
	return (CLogicPort*)pcPort;
}


//////////////////////////////////////////////////////////////////////////
//
// The rising edges of the voltage a port drives, sampled: their number and
// the average time between them.
//
//////////////////////////////////////////////////////////////////////////
struct SRisingEdges
{
	CLogicPort*	pcPort;
	bool		bHigh;
	size		uiRises;
	int64		iFirstRise;
	int64		iLastRise;

	void Init(CLogicPort* pcLogicPort, int64 iTime)
	{
		pcPort = pcLogicPort;
		bHigh = IsHigh(iTime);
		uiRises = 0;
		iFirstRise = 0;
		iLastRise = 0;
	}

	//NaN, when the port doesn't drive, isn't high.
	bool IsHigh(int64 iTime)
	{
		return pcPort->GetVoltageOut(iTime) > pcPort->GetVCC(iTime) / 2;
	}

	void Sample(int64 iTime)
	{
		bool	bNowHigh;

		bNowHigh = IsHigh(iTime);
		if (bNowHigh && !bHigh)
		{
			if (uiRises == 0)
			{
				iFirstRise = iTime;
			}
			iLastRise = iTime;
			uiRises++;
		}
		bHigh = bNowHigh;
	}

	int64 GetPeriod(void)
	{
		return (uiRises < 2) ? 0 : (iLastRise - iFirstRise) / (int64)(uiRises - 1);
	}
};


//////////////////////////////////////////////////////////////////////////
//
// Drawn on the canvas, zoomed in: a D flip flop is placed and a clock
// beside it, and a wire is dragged from the clock's output to the flip
// flop's clock input.  The simulation runs a while and is paused, and a
// wire drawn round it clear of its box, from the flip flop's inverted
// output out, down, under it, up its left side and into its D input (as
// three drags, each from the end of the last), feeds it back.  Both wires
// join their ports in the simulation, and once it runs again Q toggles on
// every rising clock, at half the clock's frequency.  It starts by
// itself, as the flip flop drives Q and QB from when it's made.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorDrawClockDivider(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitViewport	cViewport;
	CComponentView*		pcFlipFlop;
	CComponentView*		pcClock;
	CLogicPort*			pcClockOut;
	CLogicPort*			pcClockIn;
	CLogicPort*			pcData;
	CLogicPort*			pcInverted;
	CLogicPort*			pcQ;
	SInt32Vec2			sClockOut;
	SInt32Vec2			sClockIn;
	SInt32Vec2			sData;
	SInt32Vec2			sInverted;
	SInt32Vec2			asClockWire[3];
	SInt32Vec2			asOutAndDown[3];
	SInt32Vec2			asUnderAndUp[3];
	SInt32Vec2			asIn[2];
	SFloat64Bounds		sBox;
	SRisingEdges		sClockEdges;
	SRisingEdges		sQEdges;
	int64				iClockPeriod;
	int64				iStep;
	int64				iTime;
	int32				iLeft;
	int32				iRight;
	int32				iBottom;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcEditor->AddCircuit("Main");
	AssertTrue(pcEditor->Simulate("Main"));
	cViewport.Init(801, 601);
	cViewport.SetZoom(4);

	pcFlipFlop = PlaceOnCanvas(pcEditor, &cViewport, "DTypeFlipFlop", 0, 0);
	sClockIn = pcFlipFlop->GetPortView("CP")->GetGridPosition();
	sData = pcFlipFlop->GetPortView("D")->GetGridPosition();
	sInverted = pcFlipFlop->GetPortView("QB")->GetGridPosition();
	pcClock = PlaceOnCanvas(pcEditor, &cViewport, "Clock", sClockIn.x - 5, sClockIn.y);
	sClockOut = pcClock->GetPortView("Output")->GetGridPosition();
	AssertInt(sClockIn.y, sClockOut.y);
	iClockPeriod = (int64)(1024.0 * 1000000000.0 / ((CClockView*)pcClock)->GetFrequency());

	asClockWire[0] = sClockOut;
	asClockWire[1].Init((sClockOut.x + sClockIn.x) / 2, sClockOut.y);
	asClockWire[2] = sClockIn;
	DragOnCanvas(pcEditor, &cViewport, asClockWire, 3);

	RunOnCanvas(pcEditor, iClockPeriod * 5);

	//Paused: from the inverted output out, down, under the flip flop, up past its left side and into D, two grid
	//units clear of its box all the way round.
	AssertTrue(pcFlipFlop->GetBoundingBox(&sBox));
	iLeft = (int32)floor(sBox.sMinimum.x) - 2;
	iRight = (int32)ceil(sBox.sMaximum.x) + 2;
	iBottom = (int32)ceil(sBox.sMaximum.y) + 2;
	asOutAndDown[0] = sInverted;
	asOutAndDown[1].Init(iRight, sInverted.y);
	asOutAndDown[2].Init(iRight, iBottom);
	DragOnCanvas(pcEditor, &cViewport, asOutAndDown, 3);
	asUnderAndUp[0] = asOutAndDown[2];
	asUnderAndUp[1].Init(iLeft, iBottom);
	asUnderAndUp[2].Init(iLeft, sData.y);
	DragOnCanvas(pcEditor, &cViewport, asUnderAndUp, 3);
	asIn[0] = asUnderAndUp[2];
	asIn[1] = sData;
	DragOnCanvas(pcEditor, &cViewport, asIn, 2);

	pcClockOut = GetSimulatedPort(pcEditor, pcClock, "Output");
	pcClockIn = GetSimulatedPort(pcEditor, pcFlipFlop, "CP");
	pcInverted = GetSimulatedPort(pcEditor, pcFlipFlop, "QB");
	pcData = GetSimulatedPort(pcEditor, pcFlipFlop, "D");
	pcQ = GetSimulatedPort(pcEditor, pcFlipFlop, "Q");
	AssertNotNull(pcClockIn->GetTrace());
	AssertPointer(pcClockOut->GetTrace(), pcClockIn->GetTrace());
	AssertNotNull(pcData->GetTrace());
	AssertPointer(pcInverted->GetTrace(), pcData->GetTrace());
	AssertFalse(pcClockIn->GetTrace() == pcData->GetTrace());

	//Running again, sampled at a hundredth of the clock's period.
	iStep = iClockPeriod / 100;
	iTime = pcEditor->GetSimulation()->GetTime();
	sClockEdges.Init(pcClockOut, iTime);
	sQEdges.Init(pcQ, iTime);
	for (iTime = 0; iTime < iClockPeriod * 20; iTime += iStep)
	{
		RunOnCanvas(pcEditor, iStep);
		sClockEdges.Sample(pcEditor->GetSimulation()->GetTime());
		sQEdges.Sample(pcEditor->GetSimulation()->GetTime());
	}
	AssertTrue(sClockEdges.uiRises >= 19);
	AssertTrue(sQEdges.uiRises >= 9);
	AssertTrue(llabs(sClockEdges.GetPeriod() - iClockPeriod) <= iStep);
	AssertTrue(llabs(sQEdges.GetPeriod() - 2 * iClockPeriod) <= iStep);

	cViewport.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The view saved as XML, for comparing.
//
//////////////////////////////////////////////////////////////////////////
static void SaveViewText(CComponentView* pcView, CChars* pszText)
{
	CXMLWriter	cWriter;

	cWriter.Init();
	pcView->SaveXML(&cWriter);
	pszText->Init(cWriter.GetText());
	cWriter.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every component in the libraries, and a subcircuit instance, made again
// from its own properties is the same component: it saves the same.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPropertiesRoundTrip(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CComponentView*			pcView;
	CComponentView*			pcNew;
	CComponentProperties	cProperties;
	SComponentLibrary*		psLibrary;
	CChars					szBefore;
	CChars					szAfter;
	size					i;
	size					j;
	size					k;
	int32					x;

	sTest.Init(true);
	AddEditorInverterSubcircuit(&sTest.pEditor, &sTest.pFonts);
	pcMain = sTest.pEditor->AddCircuit("Main");
	AssertTrue(sTest.pEditor->Simulate("Main"));

	x = 0;
	for (i = 0; i < NumComponentLibraries(); i++)
	{
		psLibrary = GetComponentLibrary(i);
		for (j = 0; j < psLibrary->uiNumEntries; j++)
		{
			sTest.PointAt(x, 0);
			AssertTrue(sTest.pEditor->StartPlaceComponent(psLibrary->asEntries[j].szXMLName));
			sTest.Click(x, 0);
			x += 60;
		}
	}
	sTest.PointAt(x, 0);
	AssertTrue(sTest.pEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(x, 0);

	for (k = 0; k < pcMain->NumComponents(); k++)
	{
		pcView = pcMain->GetComponent(k);
		SaveViewText(pcView, &szBefore);
		cProperties.Init();
		sTest.pEditor->GetProperties(pcView, &cProperties);
		AssertTrue(cProperties.NumProperties() > 0);
		AssertString("name", cProperties.Get(StringCompare(pcView->GetXMLName(), "Subcircuit") == 0 ? 1 : 0)->szName.Text());
		pcNew = sTest.pEditor->SetProperties(pcView, &cProperties, pcView->GetRotation(), pcView->IsMirrored());
		AssertNotNull(pcNew);
		AssertPointer(pcNew, pcMain->GetComponent(k));
		if (pcNew->MakesComponent())
		{
			AssertNotNull(pcNew->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation()));
		}
		SaveViewText(pcNew, &szAfter);
		AssertString(szBefore.Text(), szAfter.Text());
		szAfter.Kill();
		szBefore.Kill();
		cProperties.Kill();
	}
	sTest.pEditor->GetSimulation()->RunToTime(1000000);

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A gate's properties are its name, then its family (a choice of the
// families) and power, then its own, labelled as Logicim labels its
// fields.  A pin's are split by dividers.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPropertiesListed(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CComponentProperties	cProperties;
	SComponentProperty*		psProperty;
	CPinView*				pcPin;
	SInt32Bounds			sBox;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddTestInverter(pcMain, 0, 0);
	sBox.Init(SInt32Vec2(-2, -1), SInt32Vec2(0, 1));
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(10, 0, ROT_East, "In", "LVC", false, 1, RADIX_Binary, &sBox);
	pcMain->Add(pcPin);
	AssertTrue(sTest.pEditor->Simulate("Main"));

	cProperties.Init();
	sTest.pEditor->GetProperties(pcMain->GetComponent(0), &cProperties);
	AssertSize(7, cProperties.NumProperties());
	psProperty = cProperties.Get((size)0);
	AssertString("name", psProperty->szName.Text());
	AssertString("Name", psProperty->szLabel.Text());
	AssertInt(CPT_Text, psProperty->eType);
	psProperty = cProperties.Get(1);
	AssertString("Family", psProperty->szLabel.Text());
	AssertInt(CPT_Choice, psProperty->eType);
	AssertString("LVC", psProperty->szValue.Text());
	AssertTrue(psProperty->aszChoices.NumElements() > 1);
	AssertTrue(psProperty->aszChoices.Contains("LVC"));
	psProperty = cProperties.Get(2);
	AssertString("Explicit power ports", psProperty->szLabel.Text());
	AssertInt(CPT_Boolean, psProperty->eType);
	AssertString("false", psProperty->szValue.Text());
	psProperty = cProperties.Get(3);
	AssertString("impliedVCC", psProperty->szName.Text());
	AssertString("Implied VCC", psProperty->szLabel.Text());
	AssertInt(CPT_Float, psProperty->eType);
	psProperty = cProperties.Get(4);
	AssertString("Input count", psProperty->szLabel.Text());
	AssertInt(CPT_Integer, psProperty->eType);
	AssertString("1", psProperty->szValue.Text());
	AssertString("Input width", cProperties.Get(5)->szLabel.Text());
	AssertString("Pin spacing", cProperties.Get(6)->szLabel.Text());
	AssertString("1", cProperties.Get(6)->szValue.Text());
	cProperties.Kill();

	cProperties.Init();
	sTest.pEditor->GetProperties(pcPin, &cProperties);
	AssertString("bitWidth", cProperties.Get(1)->szName.Text());
	AssertInt(CPT_Divider, cProperties.Get("instanceLocation")->eType);
	AssertString("Instance location", cProperties.Get("instanceLocation")->szLabel.Text());
	AssertString("Left", cProperties.Get("alignment")->szValue.Text());
	AssertString("Centre", cProperties.Get("anchour")->szValue.Text());
	AssertInt(CPT_Divider, cProperties.Get("instanceDisplay")->eType);
	AssertString("Binary", cProperties.Get("radix")->szValue.Text());
	cProperties.Kill();

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What's logged until StopLogCapture is kept as well as written to the
// log as usual.
//
//////////////////////////////////////////////////////////////////////////
static void StartLogCapture(CMemoryFile* pcCapture)
{
	pcCapture->Init();
	gcLogger.AddOutput(pcCapture);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void StopLogCapture(CMemoryFile* pcCapture, CChars* pszLogged)
{
	gcLogger.RemoveOutput(pcCapture);
	pszLogged->Init();
	pszLogged->Append((char*)pcCapture->GetBufferPointer(), (size)pcCapture->Size());
	pcCapture->Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The number of times szText is in szLogged.
//
//////////////////////////////////////////////////////////////////////////
static size CountLogged(CChars* pszLogged, const char* szText)
{
	size	uiCount;
	char*	sz;

	uiCount = 0;
	sz = strstr(pszLogged->Text(), szText);
	while (sz != NULL)
	{
		uiCount++;
		sz = strstr(sz + strlen(szText), szText);
	}
	return uiCount;
}


//////////////////////////////////////////////////////////////////////////
//
// Editing a wired inverter's properties keeps it wired and selected: given
// a new name and a width out of range, which is clamped (and can't be
// wired, which is logged as the one error), then its width back, it still
// drives its output with nothing logged, and the circuit's components
// and traces don't pile up; turned, it stays where it is.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPropertiesEdited(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CInverterView*			pcInverter;
	CComponentView*			pcNew;
	CComponentProperties	cProperties;
	CCircuit*				pcCircuit;
	SFloat64Vec2			sCentre;
	size					uiIntegratedCircuits;
	size					uiTraces;
	SLogConfig				sLogConfig;
	CMemoryFile				cCapture;
	CChars					szLogged;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	pcInverter = AddTestInverter(pcMain, -3, -2);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	pcCircuit = sTest.pEditor->GetSimulation()->GetCircuit();
	uiIntegratedCircuits = pcCircuit->NumIntegratedCircuits();
	uiTraces = pcCircuit->NumTraces();

	sCentre = GetCentre(pcInverter);
	sTest.Click(sCentre.x, sCentre.y);
	AssertPointer(pcInverter, sTest.pEditor->GetPropertiesComponent());
	cProperties.Init();
	sTest.pEditor->GetProperties(pcInverter, &cProperties);
	AssertTrue(cProperties.SetValue("name", "U1"));
	AssertTrue(cProperties.SetValue("inputWidth", "100"));
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	StartLogCapture(&cCapture);
	pcNew = sTest.pEditor->SetProperties(pcInverter, &cProperties, ROT_East, false);
	StopLogCapture(&cCapture, &szLogged);
	gcLogger.SetConfig(&sLogConfig);
	cProperties.Kill();
	AssertSize(1, CountLogged(&szLogged, "ERROR: "));
	AssertSize(1, CountLogged(&szLogged, "Ports of different widths are connected at [-4, -2]."));
	szLogged.Kill();
	AssertNotNull(pcNew);
	AssertString("U1", pcNew->GetName());
	AssertInt(RADIX_MAX_BIT_WIDTH, ((CInverterView*)pcNew)->GetInputWidth());
	AssertTrue(sTest.pEditor->GetSelection()->Contains(pcNew));

	cProperties.Init();
	sTest.pEditor->GetProperties(pcNew, &cProperties);
	AssertTrue(cProperties.SetValue("inputWidth", "1"));
	StartLogCapture(&cCapture);
	pcNew = sTest.pEditor->SetProperties(pcNew, &cProperties, ROT_East, false);
	StopLogCapture(&cCapture, &szLogged);
	cProperties.Kill();
	AssertSize(0, szLogged.Length());
	szLogged.Kill();
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	AssertSize(uiIntegratedCircuits, pcCircuit->NumIntegratedCircuits());
	AssertSize(uiTraces, pcCircuit->NumTraces());

	cProperties.Init();
	sTest.pEditor->GetProperties(pcNew, &cProperties);
	pcNew = sTest.pEditor->SetProperties(pcNew, &cProperties, ROT_South, false);
	cProperties.Kill();
	AssertInt(ROT_South, pcNew->GetRotation());
	AssertInt(-3, pcNew->GetPosition().x);
	AssertInt(-2, pcNew->GetPosition().y);

	//The implied VCC is set as a property and kept when other properties are.
	cProperties.Init();
	sTest.pEditor->GetProperties(pcNew, &cProperties);
	AssertTrue(cProperties.SetValue("impliedVCC", "3.3"));
	pcNew = sTest.pEditor->SetProperties(pcNew, &cProperties, ROT_South, false);
	cProperties.Kill();
	AssertFloat(3.3f, pcNew->GetIntegratedCircuitView()->GetImpliedVcc(), 3);
	cProperties.Init();
	sTest.pEditor->GetProperties(pcNew, &cProperties);
	AssertTrue(cProperties.SetValue("name", "U2"));
	pcNew = sTest.pEditor->SetProperties(pcNew, &cProperties, ROT_South, false);
	cProperties.Kill();
	AssertString("U2", pcNew->GetName());
	AssertFloat(3.3f, pcNew->GetIntegratedCircuitView()->GetImpliedVcc(), 3);

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The stack from the editor's undo plan: the start, edit A, a selection,
// edit B and two selections.  Undo goes back to before the last edit,
// redo forward to after the next one (or to the end), and stepping one
// snapshot at a time.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoStack(void)
{
	CUndoStack	cStack;

	cStack.Init();
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindUndo(false));
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindRedo(false));
	cStack.Push((char*)"start", false);
	cStack.Push((char*)"A", false);
	cStack.Push((char*)"select", true);
	cStack.Push((char*)"B", false);
	cStack.Push((char*)"select again", true);
	cStack.Push((char*)"select once more", true);
	AssertSize(6, cStack.NumSnapshots());
	AssertSize(5, cStack.GetCurrent());
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindRedo(false));
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindRedo(true));

	AssertSize(2, cStack.FindUndo(false));
	AssertSize(4, cStack.FindUndo(true));
	cStack.MoveTo(2);
	AssertSize(0, cStack.FindUndo(false));
	AssertSize(3, cStack.FindRedo(false));
	AssertSize(3, cStack.FindRedo(true));
	cStack.MoveTo(0);
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindUndo(false));
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindUndo(true));
	AssertSize(1, cStack.FindRedo(false));
	cStack.MoveTo(3);
	AssertSize(5, cStack.FindRedo(false));
	AssertSize(4, cStack.FindRedo(true));

	//Only selections after the start: undo has nothing to go back before.
	cStack.MoveTo(2);
	cStack.Push((char*)"C", false);
	AssertSize(4, cStack.NumSnapshots());
	AssertSize(3, cStack.GetCurrent());
	AssertString("C", cStack.Get(3));
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindRedo(false));
	cStack.Kill();

	cStack.Init(3);
	cStack.Push((char*)"start", false);
	cStack.Push((char*)"select", true);
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, cStack.FindUndo(false));
	AssertSize(0, cStack.FindUndo(true));
	cStack.Push((char*)"a", false);
	cStack.Push((char*)"b", false);
	AssertSize(3, cStack.NumSnapshots());
	AssertSize(2, cStack.GetCurrent());
	AssertString("select", cStack.Get(0));
	AssertString("b", cStack.Get(2));
	cStack.Clear();
	AssertSize(0, cStack.NumSnapshots());
	cStack.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void SaveEditorText(CCircuitEditor* pcEditor, CChars* pszText)
{
	CXMLWriter	cWriter;

	cWriter.Init();
	pcEditor->SaveXML(&cWriter);
	pszText->Init(cWriter.GetText());
	cWriter.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The project, simulation and all, is as it was saved in szExpected.
//
//////////////////////////////////////////////////////////////////////////
static void AssertEditorText(CChars* pszExpected, CCircuitEditor* pcEditor)
{
	CChars	szText;

	SaveEditorText(pcEditor, &szText);
	AssertString(pszExpected->Text(), szText.Text());
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Placing an inverter, selecting it and deleting it.  Undo goes back to
// before the delete, with it selected, then to before the placement,
// past the selection; redo goes forward to after the placement, then
// past the selection to after the delete; stepping goes through the
// selection.  A change after undoing drops what could be redone, turning
// is undone with the placement rotation, and an edit in progress is
// discarded.  The views are made again by each undo, so they're looked up
// afresh.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndo(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	CChars				szStart;
	CChars				szPlaced;
	CChars				szSelected;
	CChars				szDeleted;
	SFloat64Vec2		sCentre;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AssertSize(0, pcUndo->NumSnapshots());
	AssertTrue(pcEditor->Simulate("Main"));
	AssertSize(1, pcUndo->NumSnapshots());
	AssertTrue(pcEditor->Simulate("Main"));
	AssertSize(1, pcUndo->NumSnapshots());
	AssertFalse(pcEditor->CanUndo());
	AssertFalse(pcEditor->CanUndo(true));
	AssertFalse(pcEditor->CanRedo());
	SaveEditorText(pcEditor, &szStart);

	sTest.PointAt(-2.9, -2.2);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	sTest.Click(-2.9, -2.2);
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertSize(2, pcUndo->NumSnapshots());
	AssertFalse(pcUndo->IsSelectionOnly(1));
	SaveEditorText(pcEditor, &szPlaced);

	sCentre = GetCentre(pcEditor->GetCircuit()->GetComponent(1));
	sTest.Click(sCentre.x, sCentre.y);
	AssertSize(1, pcEditor->GetSelection()->NumComponents());
	AssertSize(3, pcUndo->NumSnapshots());
	AssertTrue(pcUndo->IsSelectionOnly(2));
	SaveEditorText(pcEditor, &szSelected);

	AssertTrue(pcEditor->Delete());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertSize(4, pcUndo->NumSnapshots());
	SaveEditorText(pcEditor, &szDeleted);

	AssertTrue(pcEditor->Undo());
	AssertSize(2, pcUndo->GetCurrent());
	AssertEditorText(&szSelected, pcEditor);
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertSize(1, pcEditor->GetSelection()->NumComponents());
	AssertPointer(pcEditor->GetCircuit()->GetComponent(1), pcEditor->GetSelection()->GetComponent(0));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	AssertTrue(pcEditor->Undo());
	AssertSize(0, pcUndo->GetCurrent());
	AssertEditorText(&szStart, pcEditor);
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertFalse(pcEditor->CanUndo());
	AssertFalse(pcEditor->Undo());
	AssertSize(0, pcUndo->GetCurrent());

	AssertTrue(pcEditor->Redo());
	AssertSize(1, pcUndo->GetCurrent());
	AssertEditorText(&szPlaced, pcEditor);
	AssertTrue(pcEditor->GetSelection()->IsEmpty());
	AssertTrue(pcEditor->Redo());
	AssertSize(3, pcUndo->GetCurrent());
	AssertEditorText(&szDeleted, pcEditor);
	AssertFalse(pcEditor->CanRedo());
	AssertFalse(pcEditor->Redo());

	AssertTrue(pcEditor->Undo(true));
	AssertSize(2, pcUndo->GetCurrent());
	AssertEditorText(&szSelected, pcEditor);
	AssertTrue(pcEditor->Undo(true));
	AssertSize(1, pcUndo->GetCurrent());
	AssertEditorText(&szPlaced, pcEditor);
	AssertTrue(pcEditor->Redo(true));
	AssertSize(2, pcUndo->GetCurrent());
	AssertEditorText(&szSelected, pcEditor);

	AssertTrue(pcEditor->Undo(true));
	sCentre = GetCentre(pcEditor->GetCircuit()->GetComponent(1));
	sTest.PointAt(sCentre.x, sCentre.y);
	AssertPointer(pcEditor->GetCircuit()->GetComponent(1), pcEditor->GetHover());
	pcEditor->RotateRight();
	AssertInt(ROT_South, pcEditor->GetCircuit()->GetComponent(1)->GetRotation());
	AssertInt(ROT_South, pcEditor->GetCreationRotation());
	AssertSize(3, pcUndo->NumSnapshots());
	AssertFalse(pcEditor->CanRedo());
	AssertTrue(pcEditor->Undo());
	AssertSize(1, pcUndo->GetCurrent());
	AssertEditorText(&szPlaced, pcEditor);
	AssertInt(ROT_East, pcEditor->GetCircuit()->GetComponent(1)->GetRotation());
	AssertInt(ROT_East, pcEditor->GetCreationRotation());

	sTest.PointAt(20, 20);
	AssertTrue(pcEditor->StartPlaceComponent("Ground"));
	AssertTrue(pcEditor->IsEditing());
	AssertFalse(pcEditor->CanUndo());
	AssertTrue(pcEditor->Undo());
	AssertFalse(pcEditor->IsEditing());
	AssertSize(0, pcUndo->GetCurrent());
	AssertEditorText(&szStart, pcEditor);

	szDeleted.Kill();
	szSelected.Kill();
	szPlaced.Kill();
	szStart.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Moving a selected inverter is undone to where it was, still wired and
// selected, and redone to where it went.  Clicking it again without
// moving it changes nothing and isn't saved.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoMove(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	CChars				szSelected;
	CChars				szMoved;
	SFloat64Vec2		sCentre;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	sTest.Run();

	sCentre = GetCentre(pcEditor->GetCircuit()->GetComponent(1));
	sTest.Click(sCentre.x, sCentre.y);
	AssertSize(2, pcUndo->NumSnapshots());
	AssertTrue(pcUndo->IsSelectionOnly(1));
	SaveEditorText(pcEditor, &szSelected);

	sTest.Click(sCentre.x, sCentre.y);
	AssertSize(2, pcUndo->NumSnapshots());

	pcEditor->SetModifiers(true, false);
	sTest.Drag(sCentre.x, sCentre.y, sCentre.x, sCentre.y + 10);
	pcEditor->SetModifiers(false, false);
	AssertInt(8, pcEditor->GetCircuit()->GetComponent(1)->GetPosition().y);
	AssertSize(3, pcUndo->NumSnapshots());
	AssertFalse(pcUndo->IsSelectionOnly(2));
	SaveEditorText(pcEditor, &szMoved);

	AssertTrue(pcEditor->Undo());
	AssertSize(1, pcUndo->GetCurrent());
	AssertEditorText(&szSelected, pcEditor);
	AssertInt(-3, pcEditor->GetCircuit()->GetComponent(1)->GetPosition().x);
	AssertInt(-2, pcEditor->GetCircuit()->GetComponent(1)->GetPosition().y);
	AssertTrue(pcEditor->GetSelection()->Contains(pcEditor->GetCircuit()->GetComponent(1)));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, -2));

	AssertTrue(pcEditor->Redo());
	AssertSize(2, pcUndo->GetCurrent());
	AssertEditorText(&szMoved, pcEditor);
	AssertInt(8, pcEditor->GetCircuit()->GetComponent(1)->GetPosition().y);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(6, 8));

	szMoved.Kill();
	szSelected.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A wire pulled from an inverter's output is undone and redone, and the
// simulation follows it.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoPullWire(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CGroundView*		pcGround;
	CUndoStack*			pcUndo;
	size				uiTraces;
	SInt32Vec2			sPoint;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-8, -3, ROT_North, "");
	pcMain->Add(pcGround);
	pcMain->AddTraces(-8, -3, -4, -2);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	uiTraces = pcMain->NumTraces();
	sPoint.Init(3, -2);

	sTest.Press(-1, -2);
	sTest.PointAt(3, -2);
	sTest.PointAt(6, -2);
	AssertSize(1, pcUndo->NumSnapshots());
	sTest.Release(6, -2);
	AssertSize(uiTraces + 1, pcEditor->GetCircuit()->NumTraces());
	AssertSize(2, pcUndo->NumSnapshots());
	AssertFalse(pcUndo->IsSelectionOnly(1));

	AssertTrue(pcEditor->Undo());
	AssertSize(uiTraces, pcEditor->GetCircuit()->NumTraces());
	AssertNull(pcEditor->GetCircuit()->GetTraceAt(sPoint));

	AssertTrue(pcEditor->Redo());
	AssertSize(uiTraces + 1, pcEditor->GetCircuit()->NumTraces());
	AssertNotNull(pcEditor->GetCircuit()->GetTraceAt(sPoint));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Renaming a selected inverter is undone to its old name, still
// selected, and redone.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoProperties(void)
{
	SEditorTest				sTest;
	CCircuitEditor*			pcEditor;
	CCircuitView*			pcMain;
	CComponentView*			pcInverter;
	CComponentProperties	cProperties;
	CUndoStack*				pcUndo;
	SFloat64Vec2			sCentre;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));

	pcInverter = pcEditor->GetCircuit()->GetComponent(1);
	sCentre = GetCentre(pcInverter);
	sTest.Click(sCentre.x, sCentre.y);
	cProperties.Init();
	pcEditor->GetProperties(pcInverter, &cProperties);
	AssertTrue(cProperties.SetValue("name", "U1"));
	AssertNotNull(pcEditor->SetProperties(pcInverter, &cProperties, ROT_East, false));
	cProperties.Kill();
	AssertString("U1", pcEditor->GetCircuit()->GetComponent(1)->GetName());
	AssertSize(3, pcUndo->NumSnapshots());
	AssertFalse(pcUndo->IsSelectionOnly(2));

	AssertTrue(pcEditor->Undo());
	AssertSize(1, pcUndo->GetCurrent());
	AssertString("", pcEditor->GetCircuit()->GetComponent(1)->GetName());
	AssertTrue(pcEditor->GetSelection()->Contains(pcEditor->GetCircuit()->GetComponent(1)));

	AssertTrue(pcEditor->Redo());
	AssertString("U1", pcEditor->GetCircuit()->GetComponent(1)->GetName());
	AssertTrue(pcEditor->GetSelection()->Contains(pcEditor->GetCircuit()->GetComponent(1)));
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Turning a component while it's placed isn't saved until it's put down;
// undoing the placement takes it away and turns new components back.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoPlaceTurned(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CUndoStack*			pcUndo;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	AddGroundAndOutput(pcEditor->AddCircuit("Main"));
	AssertTrue(pcEditor->Simulate("Main"));
	AssertInt(ROT_East, pcEditor->GetCreationRotation());

	sTest.PointAt(10, 10);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	pcEditor->RotateRight();
	AssertSize(1, pcUndo->NumSnapshots());
	AssertFalse(pcEditor->CanUndo());
	sTest.Click(10, 10);
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertInt(ROT_South, pcEditor->GetCircuit()->GetComponent(1)->GetRotation());
	AssertInt(ROT_South, pcEditor->GetCreationRotation());
	AssertSize(2, pcUndo->NumSnapshots());

	AssertTrue(pcEditor->Undo());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertInt(ROT_East, pcEditor->GetCreationRotation());

	AssertTrue(pcEditor->Redo());
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertInt(ROT_South, pcEditor->GetCircuit()->GetComponent(1)->GetRotation());
	AssertInt(ROT_South, pcEditor->GetCreationRotation());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A rectangle, a click on a wire and a click on nothing each change only
// the selection; one that leaves it as it was isn't saved.  With nothing
// but selections since the start undo has nothing to go back before and
// stepping goes back through each selection; redo goes past them all to
// the next change.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoSelections(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	CCircuitSelection*	pcSelection;
	SFloat64Vec2		sA;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcSelection = pcEditor->GetSelection();
	pcMain = pcEditor->AddCircuit("Main");
	AddTestInverter(pcMain, -3, -2);
	AddTestInverter(pcMain, -3, 3);
	pcMain->AddTrace(-1, -2, 6, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	sA = GetCentre(pcMain->GetComponent(0));

	sTest.Drag(-10, -5, 0, 0);
	AssertSize(1, pcSelection->NumComponents());
	AssertSize(2, pcUndo->NumSnapshots());
	AssertTrue(pcUndo->IsSelectionOnly(1));
	sTest.Drag(-10, -5, 0, 0);
	AssertSize(2, pcUndo->NumSnapshots());

	sTest.Click(3, -2);
	AssertSize(1, pcSelection->NumTraces());
	AssertSize(3, pcUndo->NumSnapshots());
	AssertTrue(pcUndo->IsSelectionOnly(2));

	sTest.Click(20.2, 20.2);
	AssertTrue(pcSelection->IsEmpty());
	AssertSize(4, pcUndo->NumSnapshots());
	AssertTrue(pcUndo->IsSelectionOnly(3));
	sTest.Click(20.2, 20.2);
	AssertSize(4, pcUndo->NumSnapshots());

	sTest.Click(sA.x, sA.y);
	AssertSize(5, pcUndo->NumSnapshots());
	AssertFalse(pcEditor->CanUndo());
	AssertFalse(pcEditor->Undo());
	AssertSize(4, pcUndo->GetCurrent());
	AssertTrue(pcEditor->CanUndo(true));

	AssertTrue(pcEditor->Delete());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertSize(6, pcUndo->NumSnapshots());

	AssertTrue(pcEditor->Undo());
	AssertSize(4, pcUndo->GetCurrent());
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertSize(1, pcSelection->NumComponents());
	AssertPointer(pcEditor->GetCircuit()->GetComponent(0), pcSelection->GetComponent(0));

	AssertTrue(pcEditor->Undo(true));
	AssertTrue(pcSelection->IsEmpty());
	AssertTrue(pcEditor->Undo(true));
	AssertSize(0, pcSelection->NumComponents());
	AssertSize(1, pcSelection->NumTraces());
	AssertTrue(pcEditor->Undo(true));
	AssertSize(1, pcSelection->NumComponents());
	AssertSize(0, pcSelection->NumTraces());
	AssertTrue(pcEditor->Undo(true));
	AssertSize(0, pcUndo->GetCurrent());
	AssertTrue(pcSelection->IsEmpty());
	AssertFalse(pcEditor->CanUndo(true));

	AssertTrue(pcEditor->Redo());
	AssertSize(5, pcUndo->GetCurrent());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertTrue(pcSelection->IsEmpty());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Undoing takes the simulation back to the time it was saved at.
// Starting to edit another circuit isn't a change; undoing a change made
// in the circuit before goes back to it.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoSimulation(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	SFloat64Vec2		sCentre;
	int64				iStart;
	int64				iSettled;
	SCircuitPlace		sPlace;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	pcEditor->AddCircuit("Other");
	AddGroundAndOutput(pcMain);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	AssertSize(1, pcUndo->NumSnapshots());
	iStart = pcEditor->GetSimulation()->GetTime();

	sTest.Run();
	iSettled = pcEditor->GetSimulation()->GetTime();
	AssertTrue(iSettled > iStart);
	AssertInt(TV_High, sTest.GetLevel(3, -2));
	sCentre = GetCentre(pcEditor->GetCircuit()->GetComponent(1));
	sTest.Click(sCentre.x, sCentre.y);

	AssertTrue(pcEditor->Undo(true));
	AssertLong(iStart, pcEditor->GetSimulation()->GetTime());
	AssertTrue(sTest.GetLevel(3, -2) != TV_High);
	AssertTrue(pcEditor->Redo(true));
	AssertLong(iSettled, pcEditor->GetSimulation()->GetTime());
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	//Going to another circuit isn't a change; undoing the selection made in Main says it's in Main, and goes back there.
	AssertTrue(pcEditor->Simulate("Other"));
	AssertString("Other", pcEditor->GetCircuit()->GetTypeName());
	AssertSize(2, pcUndo->NumSnapshots());
	AssertFalse(pcEditor->CanUndo());
	sPlace.Init();
	AssertTrue(pcEditor->GetUndoPlace(false, true, &sPlace));
	AssertString("Main", sPlace.szCircuit.Text());
	AssertString("", sPlace.szPath.Text());
	sPlace.Kill();
	AssertTrue(pcEditor->Undo(true));
	AssertString("Main", pcEditor->GetCircuit()->GetTypeName());
	AssertSize(0, pcUndo->GetCurrent());
	AssertTrue(pcEditor->Redo(true));
	AssertString("Main", pcEditor->GetCircuit()->GetTypeName());
	AssertTrue(pcEditor->GetSelection()->Contains(pcEditor->GetCircuit()->GetComponent(1)));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A saved project keeps its selection.  Loading one is saved for undo,
// after what was there before, which undoing goes back to.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoLoad(void)
{
	SEditorTest			sTest;
	Ptr<CCircuitEditor>	pLoaded;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	CFileUtil			cFileUtil;
	SFloat64Vec2		sCentre;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	sCentre = GetCentre(pcMain->GetComponent(1));
	sTest.Click(sCentre.x, sCentre.y);
	pcEditor->SetModifiers(false, true);
	sTest.Click(3, -2);
	pcEditor->SetModifiers(false, false);
	AssertSize(1, pcEditor->GetSelection()->NumComponents());
	AssertSize(1, pcEditor->GetSelection()->NumTraces());

	cFileUtil.MakeDir("Output");
	AssertTrue(pcEditor->Save("Output" _FS_ "Undo.xml"));

	pLoaded = OTMallocHeldByRoot<CCircuitEditor>(&sTest.cFamilies, Ptr<CCircuitFonts>());
	AssertTrue(pLoaded->Load("Output" _FS_ "Undo.xml"));
	AssertSize(1, pLoaded->GetUndoStack()->NumSnapshots());
	AssertFalse(pLoaded->CanUndo(true));
	AssertSize(1, pLoaded->GetSelection()->NumComponents());
	AssertPointer(pLoaded->GetCircuit()->GetComponent(1), pLoaded->GetSelection()->GetComponent(0));
	AssertSize(1, pLoaded->GetSelection()->NumTraces());
	AssertTrue(pLoaded->GetSelection()->GetTrace(0)->Contains(sTest.pEditor->GetSelection()->GetTrace(0)->GetStart()));
	ORoot()->Remove(pLoaded);
	pLoaded = NULL;

	AssertTrue(pcEditor->Delete());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertSize(4, pcUndo->NumSnapshots());
	AssertTrue(pcEditor->Load("Output" _FS_ "Undo.xml"));
	AssertSize(5, pcUndo->NumSnapshots());
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertTrue(pcEditor->Undo());
	AssertSize(3, pcUndo->GetCurrent());
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertTrue(pcEditor->Redo());
	AssertSize(2, pcEditor->GetCircuit()->NumComponents());
	AssertSize(1, pcEditor->GetSelection()->NumComponents());

	sTest.Kill();
	cFileUtil.Delete("Output" _FS_ "Undo.xml");
	cFileUtil.RemoveDir("Output");
}


//////////////////////////////////////////////////////////////////////////
//
// Placing an instance of a subcircuit is undone with its path, its
// instance simulation and its subcircuit's components, and redone with
// them.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoSubcircuit(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitSimulation*	pcSimulation;
	size				uiPaths;
	size				uiIntegratedCircuits;

	sTest.Init(true);
	pcEditor = &sTest.pEditor;
	AddEditorInverterSubcircuit(pcEditor, &sTest.pFonts);
	pcEditor->AddCircuit("Main");
	AssertTrue(pcEditor->Simulate("Main"));
	uiPaths = pcEditor->GetCircuits()->GetViewPaths()->NumViewPaths();
	uiIntegratedCircuits = pcEditor->GetSimulation()->GetCircuit()->NumIntegratedCircuits();

	sTest.PointAt(0, 0);
	AssertTrue(pcEditor->StartPlaceSubcircuit("Inverter"));
	sTest.Click(5, 5);
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertSize(2, pcEditor->GetUndoStack()->NumSnapshots());

	AssertTrue(pcEditor->Undo());
	pcSimulation = pcEditor->GetSimulation();
	AssertSize(0, pcEditor->GetCircuit()->NumComponents());
	AssertSize(uiPaths, pcEditor->GetCircuits()->GetViewPaths()->NumViewPaths());
	AssertSize(0, pcSimulation->NumInstanceSimulations());
	AssertSize(uiIntegratedCircuits, pcSimulation->GetCircuit()->NumIntegratedCircuits());

	AssertTrue(pcEditor->Redo());
	pcSimulation = pcEditor->GetSimulation();
	AssertSize(1, pcEditor->GetCircuit()->NumComponents());
	AssertString("Inverter", ((CSubcircuitInstanceView*)pcEditor->GetCircuit()->GetComponent(0))->GetTypeName());
	AssertSize(uiPaths + 1, pcEditor->GetCircuits()->GetViewPaths()->NumViewPaths());
	AssertSize(1, pcSimulation->NumInstanceSimulations());
	AssertSize(uiIntegratedCircuits + 1, pcSimulation->GetCircuit()->NumIntegratedCircuits());
	AssertNotNull(pcEditor->GetCircuit()->GetComponent(0)->GetComponent(pcEditor->GetViewPath(), pcSimulation));

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The editor keeps the last hundred snapshots.  Once the start has gone,
// only selections are left, so undo has nothing to go back before but
// stepping does.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoLimit(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CCircuitView*		pcMain;
	CUndoStack*			pcUndo;
	SFloat64Vec2		sA;
	size				i;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	pcMain = pcEditor->AddCircuit("Main");
	AddTestInverter(pcMain, -3, -2);
	AssertTrue(pcEditor->Simulate("Main"));
	sA = GetCentre(pcMain->GetComponent(0));

	for (i = 0; i < 60; i++)
	{
		sTest.Click(sA.x, sA.y);
		sTest.Click(20.2, 20.2);
	}
	AssertSize(UNDO_STACK_MAXIMUM, pcUndo->NumSnapshots());
	AssertSize(UNDO_STACK_MAXIMUM - 1, pcUndo->GetCurrent());
	AssertTrue(pcUndo->IsSelectionOnly(0));
	AssertFalse(pcEditor->CanUndo());
	AssertTrue(pcEditor->Undo(true));
	AssertSize(UNDO_STACK_MAXIMUM - 2, pcUndo->GetCurrent());
	AssertSize(1, pcEditor->GetSelection()->NumComponents());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A snapshot that can't be loaded leaves the project, and where the undo
// stack is, as they were.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorUndoBadSnapshot(void)
{
	SEditorTest			sTest;
	CCircuitEditor*		pcEditor;
	CUndoStack*			pcUndo;
	CChars				szPlaced;
	SLogConfig			sLogConfig;

	sTest.Init();
	pcEditor = &sTest.pEditor;
	pcUndo = pcEditor->GetUndoStack();
	AddGroundAndOutput(pcEditor->AddCircuit("Main"));
	AssertTrue(pcEditor->Simulate("Main"));
	sTest.PointAt(-3, -2);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	sTest.Click(-3, -2);
	SaveEditorText(pcEditor, &szPlaced);

	pcUndo->Push((char*)"<Logicim version=\"2\"><Circuits><Circuit type=\"Main\"><Nonsense/></Circuit></Circuits></Logicim>", false);
	pcUndo->MoveTo(1);
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(pcEditor->Redo());
	pcUndo->MoveTo(2);
	pcUndo->Push((char*)"Not XML at all", false);
	pcUndo->MoveTo(1);
	AssertFalse(pcEditor->Redo(true));
	gcLogger.SetConfig(&sLogConfig);
	AssertSize(1, pcUndo->GetCurrent());
	AssertEditorText(&szPlaced, pcEditor);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(3, -2));

	szPlaced.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The objects in memory of the class.
//
//////////////////////////////////////////////////////////////////////////
static size CountEditorObjects(const char* szClassName)
{
	SIndexesIterator	sIter;
	OIndex				oi;
	CPointer			p;
	size				uiCount;

	uiCount = 0;
	oi = gcObjects.StartMemoryIteration(&sIter);
	while (oi != INVALID_O_INDEX)
	{
		p = gcObjects.TestGetFromMemory(oi);
		if (StringCompare(p->ClassName(), szClassName) == 0)
		{
			uiCount++;
		}
		oi = gcObjects.IterateMemory(&sIter);
	}
	p = NULL;
	return uiCount;
}


//////////////////////////////////////////////////////////////////////////
//
// The editor is an object holding its simulation and fonts.  Simulating
// again, loading and undoing replace its one simulation, and taking the
// editor out of the root frees it, its simulation and its circuit.  The
// fonts stay while something else holds them.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorObjects(void)
{
	SEditorTest		sTest;
	CCircuitView*	pcMain;
	CFileUtil		cFileUtil;

	sTest.Init(true);
	AssertSize(1, CountEditorObjects("CCircuitEditor"));
	AssertSize(1, CountEditorObjects("CCircuitFonts"));
	AssertSize(0, CountEditorObjects("CCircuitSimulation"));
	AssertPointer(&sTest.pFonts, sTest.pEditor->GetFonts());

	pcMain = sTest.pEditor->AddCircuit("Main");
	AddGroundAndOutput(pcMain);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertSize(1, CountEditorObjects("CCircuitSimulation"));
	AssertSize(1, CountEditorObjects("CCircuit"));
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertSize(1, CountEditorObjects("CCircuitSimulation"));
	AssertSize(1, CountEditorObjects("CCircuit"));

	sTest.PointAt(-3, -2);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Inverter"));
	sTest.Click(-3, -2);
	sTest.Run();
	AssertTrue(sTest.pEditor->CanUndo());
	AssertTrue(sTest.pEditor->Undo(false));
	AssertSize(1, CountEditorObjects("CCircuitSimulation"));
	AssertSize(1, CountEditorObjects("CCircuit"));

	cFileUtil.MakeDir("Output");
	AssertTrue(sTest.pEditor->Save("Output" _FS_ "EditorObjects.xml"));
	AssertTrue(sTest.pEditor->Load("Output" _FS_ "EditorObjects.xml"));
	AssertSize(1, CountEditorObjects("CCircuitSimulation"));
	AssertSize(1, CountEditorObjects("CCircuit"));

	ORoot()->Remove(sTest.pEditor);
	sTest.pEditor = NULL;
	AssertSize(0, CountEditorObjects("CCircuitEditor"));
	AssertSize(0, CountEditorObjects("CCircuitSimulation"));
	AssertSize(0, CountEditorObjects("CCircuit"));
	AssertSize(1, CountEditorObjects("CCircuitFonts"));

	KillTestCircuitFonts(&sTest.pFonts);
	sTest.pFonts = NULL;
	AssertSize(0, CountEditorObjects("CCircuitFonts"));
	AssertSize(0, CountEditorObjects("CFontFamily"));
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The project's power-up state goes to its simulation and is saved on
// its <Circuits>; Power On/Off with nothing selected switches every
// positive supply, and with a supply selected only that one.
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditorPower(void)
{
	SEditorTest				sTest;
	CCircuitView*			pcMain;
	CPositivePowerView*		pcFirst;
	CPositivePowerView*		pcSecond;
	CPowerSource*			pcFirstSupply;
	CPowerSource*			pcSecondSupply;
	CXMLWriter				cWriter;

	sTest.Init();
	pcMain = sTest.pEditor->AddCircuit("Main");
	pcFirst = NewMalloc<CPositivePowerView>();
	pcFirst->Init(0, 0, ROT_South, "5V", 5.0f);
	pcMain->Add(pcFirst);
	pcSecond = NewMalloc<CPositivePowerView>();
	pcSecond->Init(10, 0, ROT_South, "3.3V", 3.3f);
	pcMain->Add(pcSecond);
	AssertTrue(sTest.pEditor->Simulate("Main"));
	AssertInt(PUS_Zero, sTest.pEditor->GetSimulation()->GetPowerUpState());

	sTest.pEditor->SetPowerUp(PUS_Random, 5);
	AssertInt(PUS_Random, sTest.pEditor->GetCircuits()->GetPowerUpState());
	AssertInt(PUS_Random, sTest.pEditor->GetSimulation()->GetPowerUpState());
	AssertInt(5, sTest.pEditor->GetSimulation()->GetPowerUpSeed());
	cWriter.Init();
	sTest.pEditor->SaveXML(&cWriter);
	AssertTrue(strstr(cWriter.GetText(), "<Circuits powerUp=\"Random\" powerUpSeed=\"5\">") != NULL);
	cWriter.Kill();

	pcFirstSupply = (CPowerSource*)pcFirst->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	pcSecondSupply = (CPowerSource*)pcSecond->GetComponent(sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation());
	AssertTrue(sTest.pEditor->SwitchPower());
	AssertFalse(pcFirstSupply->IsOn());
	AssertFalse(pcSecondSupply->IsOn());
	AssertTrue(sTest.pEditor->SwitchPower());
	AssertTrue(pcFirstSupply->IsOn());
	AssertTrue(pcSecondSupply->IsOn());

	sTest.pEditor->GetSelection()->Add(pcSecond);
	AssertTrue(sTest.pEditor->SwitchPower());
	AssertTrue(pcFirstSupply->IsOn());
	AssertFalse(pcSecondSupply->IsOn());

	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestCircuitEditor(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestCircuitEditorSelection();
	TestCircuitEditorPower();
	TestCircuitEditorPortHover();
	TestCircuitEditorDrawClockDivider();
	TestCircuitEditorPlace();
	TestCircuitEditorMove();
	TestCircuitEditorMoveFromJunction();
	TestCircuitEditorMoveWire();
	TestCircuitEditorMoveDetached();
	TestCircuitEditorMoveDetachedWire();
	TestCircuitEditorMoveConnectedLive();
	TestCircuitEditorMoveConnectedLoop();
	TestCircuitEditorMoveConnectedSharedNet();
	TestCircuitEditorMoveConnectedJunction();
	TestCircuitEditorMoveConnectedPortOnPort();
	TestCircuitEditorMoveConnectedWithWire();
	TestCircuitEditorMoveConnectedDanglingWire();
	TestCircuitEditorShiftPressSelects();
	TestCircuitEditorRotateAndDelete();
	TestCircuitEditorFlip();
	TestCircuitEditorSaveLoad();
	TestCircuitEditorTraceLines();
	TestCircuitEditorPullWire();
	TestCircuitEditorRouteWire();
	TestCircuitEditorSubcircuit();
	TestCircuitEditorEnterInstance();
	TestCircuitEditorInstancePins();
	TestCircuitEditorRenameCircuit();
	TestCircuitEditorNewCircuit();
	TestCircuitEditorTabs();
	TestCircuitEditorComponentLibraries();
	TestCircuitEditorPlaceEveryComponent();
	TestCircuitEditorPlaceUnits();
	TestCircuitEditorPropertiesRoundTrip();
	TestCircuitEditorPropertiesListed();
	TestCircuitEditorPropertiesEdited();
	TestCircuitEditorUndoStack();
	TestCircuitEditorUndo();
	TestCircuitEditorUndoMove();
	TestCircuitEditorUndoPullWire();
	TestCircuitEditorUndoProperties();
	TestCircuitEditorUndoPlaceTurned();
	TestCircuitEditorUndoSelections();
	TestCircuitEditorUndoSimulation();
	TestCircuitEditorUndoLoad();
	TestCircuitEditorUndoSubcircuit();
	TestCircuitEditorUndoLimit();
	TestCircuitEditorUndoBadSnapshot();
	TestCircuitEditorObjects();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

