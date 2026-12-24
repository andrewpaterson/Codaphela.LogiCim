#ifndef __CONTACT_SWITCH_VIEW_H__
#define __CONTACT_SWITCH_VIEW_H__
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
#include "UnpoweredView.h"


//A push button, a power switch or a DIP switch (CContactSwitch): a contact to a line, drawn open or closed as it is in the
//simulation, with its A pin on the left and its B pin on the right.  Its number of contacts and which of them are closed
//as it's drawn (a bit each, the first the lowest) are its properties.
class CContactSwitchView : public CUnpoweredView
{
CONSTRUCTABLE(CContactSwitchView);
protected:
	int32		miContacts;
	uint32		muiClosed;
	CArraySize	mauiOpenShapes;  //Each contact's lever, open and closed.
	CArraySize	mauiClosedShapes;

public:
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, int32 iContacts, uint32 uiClosed);
	virtual void					Kill(void);

	virtual const char*				GetType(void);
	virtual const char*				GetXMLName(void) const;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
	virtual bool					LoadXML(CMarkupTag* pcTag);
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily);
	virtual void					Paint(CCircuitPainter* pcPainter);

	virtual size					NumPanelBits(void);
	virtual bool					IsPanelInput(void);
	virtual uint64					GetPanel(CCircuitComponent* pcComponent, int64 iTime);
	virtual void					SetPanel(CTimeline* pcTimeline, CCircuitComponent* pcComponent, uint64 uiValue);
	virtual size					GetPanelBitAt(SFloat64Vec2 sGrid);

			uint32					GetClosed(void) const;

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter);
			void					AddContact(int32 iContact);
};

#endif // __CONTACT_SWITCH_VIEW_H__

