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
#include "ChipBlockView.h"


//////////////////////////////////////////////////////////////////////////
//
// psLayout is NULL for as one is placed in Logicim: its buses each one
// port, its pins a grid unit apart.
//
//////////////////////////////////////////////////////////////////////////
void CChipBlockView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, SLogicBlockLayout* psLayout)
{
	SLogicBlockLayout	sPlaced;

	if (psLayout == NULL)
	{
		sPlaced.Init();
		psLayout = &sPlaced;
	}
	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	mszPinLayout.Init(psLayout->szPinLayout);
	meKind = GetBlockKind();
	GetDefaultParams(meKind, &msParams);
	msParams.iPinSpacing = psLayout->iPinSpacing;
	msParams.Set(LBF_Buses, CanHaveBuses() && !psLayout->bSinglePins);
	ClampParams(meKind, &msParams);
	CreateChipBlock();
	CreatePowerPortViews();
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CChipBlockView::CreateChipBlock(void)
{
	CreatePartBlock(GetDescription(), GetPartNumber());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CChipBlockView::InitLaidOut(SIntegratedCircuitXML* psIntegratedCircuit, SLogicBlockLayout* psLayout)
{
	Init(psIntegratedCircuit->x, psIntegratedCircuit->y, psIntegratedCircuit->eRotation, psIntegratedCircuit->szName, psIntegratedCircuit->szFamily, psIntegratedCircuit->bExplicitPowerPorts, psLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CChipBlockView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	SaveXMLLayout(pcWriter, false);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CChipBlockView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	SLogicBlockLayout		sLayout;

	sLayout.LoadXML(pcTag, false);
	return LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit) && InitLaidOut(&sIntegratedCircuit, &sLayout);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CChipBlockView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	AddLayoutProperties(pcProperties);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CChipBlockView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	SLogicBlockLayout		sLayout;

	GetIntegratedCircuitProperties(x, y, eRotation, pcProperties, &sIntegratedCircuit);
	GetLayoutFromProperties(pcProperties, &sLayout);
	return InitLaidOut(&sIntegratedCircuit, &sLayout);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CChipBlockView::InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit) { return InitLaidOut(psIntegratedCircuit, NULL); }
bool CChipBlockView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts) { return CIntegratedCircuitView::InitPlaced(x, y, eRotation, pcCircuit, pcFonts); }
bool CChipBlockView::HasFamily(void) const { return false; }
bool CChipBlockView::CanHaveBuses(void) const { return false; }

