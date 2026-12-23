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
#ifndef __CHIP_BLOCK_VIEW_H__
#define __CHIP_BLOCK_VIEW_H__
#include "LogicBlockView.h"


//A logic block that is one real chip, of which only its layout can be chosen: a pin for each bit instead of its buses, the
//pins' spacing, and a pin layout (see CLogicBlockView).  Its kind (GetBlockKind) has its pins.  Drawn as a part's block
//with its description at the top and its part number at the bottom.
//
//It's of no logic family: its times and levels are its part's own (CFamilyVoltageConfigurationStore::GetPart).  Its family
//is saved, as every IC's is, but isn't one of its properties.
//
//It's saved with only what differs from one placed in Logicim's, so one saved before it had a layout loads as it was.
class CChipBlockView : public CLogicBlockView
{
CONSTRUCTABLE(CChipBlockView);
public:
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, SLogicBlockLayout* psLayout = NULL);

	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit) override;
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts) override;
	virtual bool					LoadXML(CMarkupTag* pcTag) override;

	virtual bool					HasFamily(void) const override;
	virtual const char*				GetDescription(void) const =0;
	virtual const char*				GetPartNumber(void) const =0;

protected:
			bool					InitLaidOut(SIntegratedCircuitXML* psIntegratedCircuit, SLogicBlockLayout* psLayout);
	virtual	void					CreateChipBlock(void);
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter) override;
	virtual	bool					CanHaveBuses(void) const override;
};


#endif // __CHIP_BLOCK_VIEW_H__

