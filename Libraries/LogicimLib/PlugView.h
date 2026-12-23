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
#ifndef __PLUG_VIEW_H__
#define __PLUG_VIEW_H__
#include "ComponentView.h"
#include "CircuitFonts.h"


#define PLUG_FONT_SIZE			10.0
#define PLUG_LEAD_WIDTH			6.0
#define NUM_PLUG_ENDS			2


//One end of a plug: the connector (or socket) szConnector of the board that is the instance named szBoard.
struct SPlugEnd
{
	CChars	szBoard;
	CChars	szConnector;

	void	Init(const char* szBoardName, const char* szConnectorName);
	void	Kill(void);
	void	Append(CChars* pszDest);
	bool	Parse(const char* szText);
};


//Two boards plugged together: each pin of one's connector is joined to the pin of the same number of the other's, so a
//machine is its boards and a plug for each connector rather than wires for each pin (see BoardConnectors.h for what is a
//connector).  The boards are instances in the plug's own circuit, found by name.  A pin only one of the connectors has, or
//that is on a supply of its board, is joined to nothing: each board has its own supplies.
//
//It's drawn as a box with its two ends, "Memory Board: J1" over "Mainboard Small: DEV3", and a thick line from it to each
//board (PaintLeads, which the circuit draws under its components).  It makes no component: CCircuitWiring joins the pins.
class CPlugView : public CComponentView
{
CONSTRUCTABLE(CPlugView);
protected:
	SPlugEnd		masEnds[NUM_PLUG_ENDS];
	SFloat64Bounds	msBox;

public:
			//noinspection DataClump: the place, name and fonts every view that measures text is initialised with.
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, SPlugEnd* asEnds, CCircuitFonts* pcFonts);
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, SPlugEnd* asEnds, SFloat64Bounds* psBox);
	virtual void					Kill(void);

	virtual const char*				GetType(void);
	virtual bool					MakesComponent(void);
	virtual CCircuitComponent*		CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies);
	virtual const char*				GetXMLName(void) const;
	virtual CPlugView*				GetPlugView(void) override;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
	virtual bool					LoadXML(CMarkupTag* pcTag);

			SPlugEnd*				GetEnd(size uiEnd);
			CCircuitInstanceView*	FindBoard(CCircuitView* pcCircuit, size uiEnd);
			bool					AppendFault(CCircuitView* pcCircuit, CChars* pszDest);
			bool					FollowBoardName(const char* szOldName, const char* szNewName, CCircuitFonts* pcFonts);
			void					PaintLeads(CCircuitPainter* pcPainter, CCircuitView* pcCircuit);

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter);
			void					InitEnds(SPlugEnd* asEnds);
			void					AddShapes(void);
			void					MeasureBox(CCircuitFonts* pcFonts);
			bool					AppendConnectorFault(CCircuitView* pcCircuit, size uiEnd, CChars* pszDest);
			bool					AppendPinFault(CCircuitView* pcCircuit, CChars* pszDest);
};


#endif // __PLUG_VIEW_H__

