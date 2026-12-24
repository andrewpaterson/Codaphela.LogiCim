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
#include "MicroprocessorLib/ContactSwitch.h"
#include "CircuitPainter.h"
#include "ComponentPlacement.h"
#include "ComponentProperties.h"
#include "ContactSwitchView.h"


#define CONTACT_SPACING			2
#define CONTACT_NUMBER_SIZE		8.0


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, int32 iContacts, uint32 uiClosed)
{
	int32	i;

	CUnpoweredView::Init(x, y, eRotation, szName);
	miContacts = iContacts;
	muiClosed = uiClosed;
	mauiOpenShapes.Init();
	mauiClosedShapes.Init();
	for (i = 0; i < miContacts; i++)
	{
		AddContact(i);
	}
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::Kill(void)
{
	mauiClosedShapes.Kill();
	mauiOpenShapes.Kill();
	CUnpoweredView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Two terminals with a lever from the left one, up or across, and the contact's
// number if there are more.
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::AddContact(int32 iContact)
{
	int32	y;
	CChars	szName;
	CChars	szNumber;

	y = iContact * CONTACT_SPACING;
	mcShapes.AddLine(-2, y, -1.2, y);
	mcShapes.AddCircle(-1, y, 0.2, true, true);
	mcShapes.AddCircle(1, y, 0.2, true, true);
	mcShapes.AddLine(1.2, y, 2, y);
	mauiOpenShapes.Add(mcShapes.NumShapes());
	mcShapes.AddLine(-0.8, y - 0.1, 0.8, y - 0.9);
	mauiClosedShapes.Add(mcShapes.NumShapes());
	mcShapes.AddLine(-0.8, y, 0.8, y);
	mcShapes.SetVisible(mauiOpenShapes.GetValue(iContact), ((muiClosed >> iContact) & 1) == 0);
	mcShapes.SetVisible(mauiClosedShapes.GetValue(iContact), ((muiClosed >> iContact) & 1) != 0);

	szNumber.Init();
	if (miContacts > 1)
	{
		szNumber.Append(iContact + 1);
		mcShapes.AddText(-1.5, y - 0.6, szNumber.Text(), CF_SansSerif, CONTACT_NUMBER_SIZE, TA_Centre);
	}
	szName.Init(szNumber.Text());
	szName.Append('A');
	AddPortView(szName.Text(), -2, y);
	szName.Set(szNumber.Text());
	szName.Append('B');
	AddPortView(szName.Text(), 2, y);
	szName.Kill();
	szNumber.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The levers as they are in the painter's simulation, or as they're drawn
// without one.
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::Paint(CCircuitPainter* pcPainter)
{
	CCircuitComponent*	pcComponent;
	uint32				uiClosed;
	int32				i;
	bool				bClosed;

	pcComponent = (pcPainter->GetCircuitSimulation() != NULL) ? GetComponent(pcPainter) : NULL;
	uiClosed = (pcComponent != NULL) ? (uint32)GetPanel(pcComponent, pcPainter->GetTime()) : muiClosed;
	for (i = 0; i < miContacts; i++)
	{
		bClosed = ((uiClosed >> i) & 1) != 0;
		mcShapes.SetVisible(mauiOpenShapes.GetValue(i), !bClosed);
		mcShapes.SetVisible(mauiClosedShapes.GetValue(i), bClosed);
	}
	CUnpoweredView::Paint(pcPainter);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CUnpoweredView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("contacts", miContacts);
	pcWriter->Attribute("closed", (int64)muiClosed);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: reads the placement and makes the view as every view does, but what it reads and checks is its own.
bool CContactSwitchView::LoadXML(CMarkupTag* pcTag)
{
	int32		x;
	int32		y;
	ERotation	eRotation;
	char*		szName;
	int32		iContacts;
	int64		iClosed;

	if (!LoadXMLPlacement(pcTag, &x, &y, &eRotation, &szName))
	{
		return false;
	}
	if (!pcTag->GetInt32Attribute("contacts", &iContacts) || (iContacts < 1) || (iContacts > CONTACT_SWITCH_MAX_CONTACTS) || !pcTag->GetInt64Attribute("closed", &iClosed) || (iClosed < 0) || (iClosed >= (int64)1 << iContacts))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs from 1 to 16 contacts and, in closed, a bit for each that is.", NULL);
	}
	Init(x, y, eRotation, szName, iContacts, (uint32)iClosed);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CContactSwitchView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	return &OTMalloc<CContactSwitch>(pcSimulation, mszName.Text(), OTMalloc<CContactSwitchPins>((size)miContacts), muiClosed);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContactSwitchView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	pcProperties->AddInteger("contacts", miContacts, 1, CONTACT_SWITCH_MAX_CONTACTS);
	pcProperties->AddInteger("closed", muiClosed, 0, ((int64)1 << CONTACT_SWITCH_MAX_CONTACTS) - 1);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new as a push button.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: names and makes the view as every view does, but what it is placed as is its own.
bool CContactSwitchView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, "S");
	Init(x, y, eRotation, szName.Text(), 1, 0);
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Contacts it no longer has aren't closed.
//
//////////////////////////////////////////////////////////////////////////
bool CContactSwitchView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	int32	iContacts;

	iContacts = (int32)pcProperties->GetInteger("contacts", miContacts);
	Init(x, y, eRotation, pcProperties->GetText("name", ""), iContacts, (uint32)pcProperties->GetInteger("closed", muiClosed) & ((1U << iContacts) - 1));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The contact whose line the point is nearest to.
//
//////////////////////////////////////////////////////////////////////////
size CContactSwitchView::GetPanelBitAt(SFloat64Vec2 sGrid)
{
	SFloat64Vec2	sContact;
	float64			fNearest;
	float64			fDistance;
	size			uiNearest;
	size			i;

	uiNearest = 0;
	fNearest = 0;
	for (i = 0; i < (size)miContacts; i++)
	{
		sContact.Init(0, (float64)i * CONTACT_SPACING);
		TransformPoint(meRotation, mbMirrored, &sContact);
		sContact.x += msPosition.x - sGrid.x;
		sContact.y += msPosition.y - sGrid.y;
		fDistance = sContact.x * sContact.x + sContact.y * sContact.y;
		if ((i == 0) || (fDistance < fNearest))
		{
			uiNearest = i;
			fNearest = fDistance;
		}
	}
	return uiNearest;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CContactSwitchView::GetType(void) { return CONTACT_SWITCH_TYPE; }
const char* CContactSwitchView::GetXMLName(void) const { return "Switch"; }
size CContactSwitchView::NumPanelBits(void) { return (size)miContacts; }
bool CContactSwitchView::IsPanelInput(void) { return true; }
uint64 CContactSwitchView::GetPanel(CCircuitComponent* pcComponent, int64 iTime) { return ((CContactSwitch*)pcComponent)->GetClosed(); }
void CContactSwitchView::SetPanel(CTimeline* pcTimeline, CCircuitComponent* pcComponent, uint64 uiValue) { ((CContactSwitch*)pcComponent)->SetClosed(pcTimeline, (uint32)uiValue); }
uint32 CContactSwitchView::GetClosed(void) const { return muiClosed; }

