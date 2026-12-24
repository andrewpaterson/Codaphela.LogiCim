#ifndef __SEGMENT_DISPLAY_VIEW_H__
#define __SEGMENT_DISPLAY_VIEW_H__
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


#define SEGMENT_DISPLAY_MAX_DIGITS	4


//Digits of seven or fourteen segments (CSegmentDisplay), drawn with the segments that are lit in the simulation.  The first
//digit's ports are on the left and the others' on the right.  Its digits, how many segments each has, and whether their
//anodes are what is common are its properties.
class CSegmentDisplayView : public CUnpoweredView
{
CONSTRUCTABLE(CSegmentDisplayView);
protected:
	int32		miDigits;
	bool		mbFourteen;
	bool		mbCommonAnode;
	size		muiFirstSegment;  //The first digit's first segment's shape, the rest after it.

public:
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, int32 iDigits, bool bFourteen, bool bCommonAnode);

	virtual const char*				GetType(void);
	virtual const char*				GetXMLName(void) const;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
	virtual bool					LoadXML(CMarkupTag* pcTag);
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily);
	virtual void					Paint(CCircuitPainter* pcPainter);

	virtual size					NumPanelBits(void);
	virtual uint64					GetPanel(CCircuitComponent* pcComponent, int64 iTime);

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter);
			size					NumSegments(void) const;
			void					AddDigitPorts(int32 iDigit, int32 x, int32 y, bool bLeft);
			void					AddDigitShapes(float64 x, float64 y);
};

#endif // __SEGMENT_DISPLAY_VIEW_H__

