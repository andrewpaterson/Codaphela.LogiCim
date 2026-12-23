#ifndef __TEST_EDITOR_H__
#define __TEST_EDITOR_H__
#include <math.h>
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "LogicimLib/CircuitEditor.h"
#include "TestLib/Assert.h"


class CInverterView;


Ptr<CCircuitFonts> LoadTestCircuitFonts(void);
void KillTestCircuitFonts(CCircuitFonts* pcFonts);
CInverterView* AddTestInverter(CCircuitView* pcCircuit, int32 x, int32 y);
void AddEditorInverterSubcircuit(CCircuitEditor* pcEditor, CCircuitFonts* pcFonts);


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


#endif // __TEST_EDITOR_H__

