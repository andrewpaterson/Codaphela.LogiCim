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
#include "MicroprocessorLib/PowerSwitch.h"
#include "ComponentPlacement.h"
#include "ComponentProperties.h"
#include "PowerSwitchView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CPowerSwitchView::Init(int32 x, int32 y, ERotation eRotation, const char* szName)
{
	SPortViewCreator	asLeft[] = { { POWER_SWITCH_PIN_IN, POWER_SWITCH_PIN_IN, 1, false, false } };
	SPortViewCreator	asRight[] = { { "D", POWER_SWITCH_PIN_DRAIN, 1, false, false }, { "S", POWER_SWITCH_PIN_SOURCE, 1, false, false } };

	CUnpoweredView::Init(x, y, eRotation, szName);
	mcShapes.AddRectangle(-2, -2, 2, 2, true, true);
	CreateLabelledPortViews(asLeft, 1, asRight, 2, -2, 2, 0, -1, 2);
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection DuplicatedCode: a view with nothing of its own to read makes itself from its placement, as a ground does.
bool CPowerSwitchView::LoadXML(CMarkupTag* pcTag)
{
	int32		x;
	int32		y;
	ERotation	eRotation;
	char*		szName;

	if (!LoadXMLPlacement(pcTag, &x, &y, &eRotation, &szName))
	{
		return false;
	}
	Init(x, y, eRotation, szName);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CPowerSwitchView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	return &OTMalloc<CPowerSwitch>(pcSimulation, mszName.Text(), OTMalloc<CPowerSwitchPins>());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: names and makes the view as every view does, but what it is placed as is its own.
bool CPowerSwitchView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, PLACED_REFERENCE);
	Init(x, y, eRotation, szName.Text());
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CPowerSwitchView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	Init(x, y, eRotation, pcProperties->GetText("name", ""));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CPowerSwitchView::GetType(void) { return POWER_SWITCH_TYPE; }
const char* CPowerSwitchView::GetXMLName(void) const { return "PowerSwitch"; }

