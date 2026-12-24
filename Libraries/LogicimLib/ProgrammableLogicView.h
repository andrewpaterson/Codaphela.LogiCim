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
#ifndef __PROGRAMMABLE_LOGIC_VIEW_H__
#define __PROGRAMMABLE_LOGIC_VIEW_H__
#include "ContentsChipView.h"


//An ATF16V8, a GAL (see CProgrammableLogic), whose contents are the JEDEC file it's programmed from.  With none it drives
//nothing.
class CProgrammableLogicView : public CContentsChipView
{
CONSTRUCTABLE(CProgrammableLogicView);
public:
	virtual const char*				GetType(void) override;
	virtual const char*				GetXMLName(void) const override;
	virtual ELogicBlockKind			GetBlockKind(void) const override;
	virtual const char*				GetPartType(void) const override;
	virtual const char*				GetDescription(void) const override;
	virtual const char*				GetPartNumber(void) const override;
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) override;

protected:
	virtual	bool					ReadContents(CIntegratedCircuit* pcChip, const char* szContents) override;
};


#endif // __PROGRAMMABLE_LOGIC_VIEW_H__

