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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/ClockOscillator.h"
#include "ComponentPlacement.h"
#include "ClockView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CClockView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, float64 fFrequency, bool bInverseOut, bool bEnable)
{
	SFloat64Vec2	asWave[CLOCK_WAVEFORM_LINES + 1];
	float64			fCentre;

	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	mfFrequency = fFrequency;
	mbInverseOut = bInverseOut;
	mbEnable = bEnable;

	if (!mbInverseOut)
	{
		mcShapes.AddRectangle(-1, -1, 1, 1, true, true);
		fCentre = 0;
	}
	else
	{
		mcShapes.AddRectangle(-1, -0.5, 1, 2.5, true, true);
		fCentre = 1;
	}

	//A square wave across the box from right to left.
	asWave[0].Init(0.5, fCentre);
	asWave[1].Init(0.5, fCentre - 0.33);
	asWave[2].Init(0, fCentre - 0.33);
	asWave[3].Init(0, fCentre + 0.33);
	asWave[4].Init(-0.5, fCentre + 0.33);
	asWave[5].Init(-0.5, fCentre);
	muiWaveform = mcShapes.NumShapes();
	mcShapes.AddPolyline(asWave, CLOCK_WAVEFORM_LINES + 1, false);

	CreatePowerPortViews();
	AddPortView("Output", 1, 0);
	if (mbInverseOut)
	{
		AddPortView("Output2", 1, 2);
	}
	if (mbEnable)
	{
		AddPortView("Enable", -1, 0);
	}
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The wave is the colour of the clock's voltage, or of a disconnected
// trace without a clock.
//
//////////////////////////////////////////////////////////////////////////
void CClockView::Paint(CCircuitPainter* pcPainter)
{
	ARGB32				sColour;
	CCircuitComponent*	pcComponent;

	pcComponent = GetComponent(pcPainter);
	if ((pcComponent != NULL) && (pcPainter->GetTime() != -1))
	{
		sColour = pcPainter->GetColours()->GetColourForVoltage(((CClockOscillator*)pcComponent)->GetInternalVoltage(pcPainter->GetTime()));
	}
	else
	{
		sColour = pcPainter->GetColours()->msDisconnectedTrace;
	}
	mcShapes.SetBorder(muiWaveform, SC_Explicit, sColour);
	CIntegratedCircuitView::Paint(pcPainter);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CClockView::GetType(void)
{
	return "Clock Oscillator";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CClockView::GetXMLName(void) const
{
	return "Clock";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CClockView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("frequency", mfFrequency);
	pcWriter->Attribute("inverseOut", mbInverseOut);
	if (mbEnable)
	{
		pcWriter->Attribute("enable", mbEnable);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The frequency is in Hertz.
//
//////////////////////////////////////////////////////////////////////////
bool CClockView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	float64		fFrequency;
	bool		bInverseOut;
	bool		bEnable;

	if (!LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit))
	{
		return false;
	}
	if (!pcTag->GetFloat64Attribute("frequency", &fFrequency) || !(fFrequency > 0))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a frequency above 0.", NULL);
	}
	if (!pcTag->GetBoolAttribute("inverseOut", &bInverseOut))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] inverseOut must be true or false.", NULL);
	}
	if (!pcTag->GetBoolAttribute("enable", &bEnable))
	{
		bEnable = false;
	}
	Init(sIntegratedCircuit.x, sIntegratedCircuit.y, sIntegratedCircuit.eRotation, sIntegratedCircuit.szName, sIntegratedCircuit.szFamily, sIntegratedCircuit.bExplicitPowerPorts, fFrequency, bInverseOut, bEnable);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CClockView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	CClockOscillator*		pcClock;

	pcClock = &OTMalloc<CClockOscillator>(pcSimulation, mszName.Text(), OTMalloc<CClockOscillatorPins>(pcFamily, mbInverseOut, mbEnable), (float32)mfFrequency);
	return pcClock;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
float64 CClockView::GetFrequency(void) const { return mfFrequency; }
bool CClockView::IsInverseOut(void) const { return mbInverseOut; }
bool CClockView::HasEnable(void) const { return mbEnable; }


//////////////////////////////////////////////////////////////////////////
//
// As Logicim's ClockProperties, the frequency in MHz.
//
//////////////////////////////////////////////////////////////////////////
void CClockView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	pcProperties->AddFloat("frequency", "MHz", mfFrequency / 1000000.0, 0.000001, 999000.0);
	pcProperties->AddBoolean("inverseOut", mbInverseOut);
	pcProperties->AddBoolean("enable", mbEnable);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new at 25MHz.
//
//////////////////////////////////////////////////////////////////////////
bool CClockView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, PLACED_REFERENCE);
	Init(x, y, eRotation, szName.Text(), PLACED_FAMILY, false, 25000000.0, false);
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CClockView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("family", ""), pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts), pcProperties->GetFloat("frequency", mfFrequency / 1000000.0) * 1000000.0, pcProperties->GetBoolean("inverseOut", mbInverseOut), pcProperties->GetBoolean("enable", mbEnable));
	return true;
}
