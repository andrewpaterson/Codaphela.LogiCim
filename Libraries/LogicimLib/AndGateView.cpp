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
#include "MicroprocessorLib/AndGate.h"
#include "AndGateView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CAndGateView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, int iInputCount, int iInputWidth, int iPinSpacing)
{
	InitAnd(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, iInputCount, iInputWidth, false, iPinSpacing);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CAndGateView::InitAnd(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, int iInputCount, int iInputWidth, bool bNegated, int iPinSpacing)
{
	CLogicGateView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, iInputCount, iInputWidth, bNegated);
	SetPinSpacing(iPinSpacing);
	CreateShapes();
	CreateGatePortViews(0);
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The back is filled first, then the front, then the sides and back are
// outlined so the front's fill doesn't cover them.
//
//////////////////////////////////////////////////////////////////////////
void CAndGateView::CreateShapes(void)
{
	AddAndShapes(&mcShapes, 0, 0, GetBodyInputCount(miInputCount, miPinSpacing));
}


//////////////////////////////////////////////////////////////////////////
//
// An AND gate of iInputCount inputs with its position at (x, y), so its
// inputs are at x - 1 and its output at x + 2.
//
//////////////////////////////////////////////////////////////////////////
void CAndGateView::AddAndShapes(CComponentShapes* pcShapes, float64 x, float64 y, int iInputCount)
{
	float64			fHeight;
	float64			fBack;
	SFloat64Vec2	asBracket[4];

	fHeight = CalculateWidth(iInputCount);
	fBack = 0.5 - 1.4;

	pcShapes->AddRectangle(x + fBack, y - fHeight, x + 0.5, y + fHeight, true, false);
	pcShapes->AddArc(x + 0.4, y, 1.5, fHeight, -90, 180, true, true);
	asBracket[0].Init(x + 0.5, y - fHeight);
	asBracket[1].Init(x + fBack, y - fHeight);
	asBracket[2].Init(x + fBack, y + fHeight);
	asBracket[3].Init(x + 0.5, y + fHeight);
	pcShapes->AddPolyline(asBracket, 4, false);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CAndGateView::GetType(void)
{
	return "AND Gate";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CAndGateView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	if (mbNegated)
	{
		return &OTMalloc<CNandGate>(pcSimulation, mszName.Text(), OTMalloc<CAndGatePins>(miInputCount * miInputWidth, pcFamily));
	}
	return &OTMalloc<CAndGate>(pcSimulation, mszName.Text(), OTMalloc<CAndGatePins>(miInputCount * miInputWidth, pcFamily));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CNandGateView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, int iInputCount, int iInputWidth, int iPinSpacing)
{
	InitAnd(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, iInputCount, iInputWidth, true, iPinSpacing);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CNandGateView::GetType(void)
{
	return "NAND Gate";
}



//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CAndGateView::GetXMLName(void) const
{
	return "AndGate";
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
//noinspection DuplicatedCode: each gate's own Init, which isn't virtual.
bool CAndGateView::InitGate(SLogicGateXML* psGate)
{
	Init(psGate->sIntegratedCircuit.x, psGate->sIntegratedCircuit.y, psGate->sIntegratedCircuit.eRotation, psGate->sIntegratedCircuit.szName, psGate->sIntegratedCircuit.szFamily, psGate->sIntegratedCircuit.bExplicitPowerPorts, psGate->iInputCount, psGate->iInputWidth, psGate->iPinSpacing);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CNandGateView::GetXMLName(void) const
{
	return "NandGate";
}


//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////
//noinspection DuplicatedCode: each gate's own Init, which isn't virtual.
bool CNandGateView::InitGate(SLogicGateXML* psGate)
{
	Init(psGate->sIntegratedCircuit.x, psGate->sIntegratedCircuit.y, psGate->sIntegratedCircuit.eRotation, psGate->sIntegratedCircuit.szName, psGate->sIntegratedCircuit.szFamily, psGate->sIntegratedCircuit.bExplicitPowerPorts, psGate->iInputCount, psGate->iInputWidth, psGate->iPinSpacing);
	return true;
}

