#ifndef __UNPOWERED_VIEW_H__
#define __UNPOWERED_VIEW_H__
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
#include "IntegratedCircuitView.h"


//A view of a part that has no power, and so no family and no supplies: an RC element, a switch, a display.  It's saved with
//its placement only, and what its own class adds.
class CUnpoweredView : public CIntegratedCircuitView
{
CONSTRUCTABLE(CUnpoweredView);
public:
			void				Init(int32 x, int32 y, ERotation eRotation, const char* szName);

	virtual CCircuitComponent*	CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies);

protected:
	virtual	void				SaveXMLAttributes(CXMLWriter* pcWriter);
};

#endif // __UNPOWERED_VIEW_H__

