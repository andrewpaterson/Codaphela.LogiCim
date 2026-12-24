/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogicimLib

Codaphela LogicimLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogicimLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela LogicimLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/SwitchDebouncer.h"
#include "MicroprocessorLib/LongTime.h"
#include "CircuitTest.h"
#include "ComponentPlacement.h"
#include "ComponentProperties.h"
#include "SwitchDebouncerView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSwitchDebouncerView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, int64 iDebounceTime)
{
	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	miDebounceTime = iDebounceTime;
	mcShapes.AddRectangle(-2, -1, 2, 1, true, true);
	CreatePowerPortViews();
	AddPortView(SWITCH_DEBOUNCER_PIN_IN, -3, 0)->SetText(SWITCH_DEBOUNCER_PIN_IN);
	mcShapes.AddLine(-3, 0, -2, 0);
	AddPortView(SWITCH_DEBOUNCER_PIN_OUT, 3, 0)->SetText(SWITCH_DEBOUNCER_PIN_OUT);
	mcShapes.AddLine(2, 0, 3, 0);
	mcShapes.AddText(-1.8, 0, "IN", CF_SansSerif, PORT_LABEL_FONT_SIZE, TA_Left);
	mcShapes.AddText(1.8, 0, "OUT", CF_SansSerif, PORT_LABEL_FONT_SIZE, TA_Right);
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The debounce time is in nanoseconds.
//
//////////////////////////////////////////////////////////////////////////
void CSwitchDebouncerView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("debounceTime", TimeToNanoseconds(miDebounceTime));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: reads the placement and makes the view as every view does, but what it reads and checks is its own.
bool CSwitchDebouncerView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	float64					fTime;

	if (!LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit))
	{
		return false;
	}
	if (!pcTag->GetFloat64Attribute("debounceTime", &fTime) || !(fTime > 0))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a debounceTime of more than 0 nanoseconds.", NULL);
	}
	Init(sIntegratedCircuit.x, sIntegratedCircuit.y, sIntegratedCircuit.eRotation, sIntegratedCircuit.szName, sIntegratedCircuit.szFamily, sIntegratedCircuit.bExplicitPowerPorts, NanosecondsToTime(fTime));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CSwitchDebouncerView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	CSwitchDebouncer*	pcDebouncer;

	pcDebouncer = &OTMalloc<CSwitchDebouncer>(pcSimulation, mszName.Text(), OTMalloc<CSwitchDebouncerPins>((CVoltageConfigurationSource*)pcFamily));
	pcDebouncer->SetDebounceTime(miDebounceTime);
	return pcDebouncer;
}


ECircuitTestChange CSwitchDebouncerView::GetTestChange(void) { return CTC_DebounceTime; }


//////////////////////////////////////////////////////////////////////////
//
// It waits for another time in a test, as a real one's is too long to simulate.
//
//////////////////////////////////////////////////////////////////////////
bool CSwitchDebouncerView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	if ((psPart->iDebounceTime <= 0) || (psPart->iResetTime >= 0) || !psPart->szContents.Empty())
	{
		pszReason->Append("a switch debouncer needs a debounce time and nothing else");
		return false;
	}
	((CSwitchDebouncer*)pcComponent)->SetDebounceTime(psPart->iDebounceTime);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The debounce time in milliseconds.
//
//////////////////////////////////////////////////////////////////////////
void CSwitchDebouncerView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	AddFamilyProperty(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	pcProperties->AddFloat("debounceTime", "ms", TimeToNanoseconds(miDebounceTime) / 1000000.0, 0.000001, 10000.0);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new as a MAX6816.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: names and makes the view as every view does, but what it is placed as is its own.
bool CSwitchDebouncerView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, PLACED_REFERENCE);
	Init(x, y, eRotation, szName.Text(), PLACED_FAMILY, false, NanosecondsToTime((int64)SWITCH_DEBOUNCER_TIME));
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CSwitchDebouncerView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SIntegratedCircuitXML	sIntegratedCircuit;

	GetIntegratedCircuitProperties(x, y, eRotation, pcProperties, &sIntegratedCircuit);
	Init(x, y, eRotation, sIntegratedCircuit.szName, sIntegratedCircuit.szFamily, sIntegratedCircuit.bExplicitPowerPorts, NanosecondsToTime(pcProperties->GetFloat("debounceTime", TimeToNanoseconds(miDebounceTime) / 1000000.0) * 1000000.0));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSwitchDebouncerView::GetType(void) { return SWITCH_DEBOUNCER_TYPE; }
const char* CSwitchDebouncerView::GetXMLName(void) const { return "SwitchDebouncer"; }

