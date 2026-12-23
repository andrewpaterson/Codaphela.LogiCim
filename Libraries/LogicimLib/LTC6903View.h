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
#ifndef __LTC6903_VIEW_H__
#define __LTC6903_VIEW_H__
#include "ChipBlockView.h"


//An LTC6903, an oscillator whose frequency is set over its serial pins (see CLTC6903).
class CLTC6903View : public CChipBlockView
{
CONSTRUCTABLE(CLTC6903View);
public:
	virtual const char*				GetType(void) override;
	virtual const char*				GetXMLName(void) const override;
	virtual ELogicBlockKind			GetBlockKind(void) const override;
	virtual const char*				GetPartType(void) const override;
	virtual const char*				GetDescription(void) const override;
	virtual const char*				GetPartNumber(void) const override;
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) override;
};


#endif // __LTC6903_VIEW_H__

