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
#include "ChipBlockView.h"


class CProgrammableLogic;


//An ATF16V8, a GAL (see CProgrammableLogic).  Its contents are the JEDEC file it's programmed from, read as it's simulated,
//or none, and its path is as a memory's is (see CMemoryView).  With none, or one that can't be read, it drives nothing.
class CProgrammableLogicView : public CChipBlockView
{
CONSTRUCTABLE(CProgrammableLogicView);
protected:
	CChars	mszContents;

public:
	//noinspection LongParameterList: every IC view's Init has the first six; the rest that could be grouped are in psLayout.
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szContents, SLogicBlockLayout* psLayout = NULL);
	virtual void					Kill(void) override;

	virtual const char*				GetType(void) override;
	virtual const char*				GetXMLName(void) const override;
	virtual ELogicBlockKind			GetBlockKind(void) const override;
	virtual const char*				GetPartType(void) const override;
	virtual const char*				GetDescription(void) const override;
	virtual const char*				GetPartNumber(void) const override;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit) override;
	virtual bool					LoadXML(CMarkupTag* pcTag) override;
	virtual void					ChangeFilePaths(const char* szDirectory, bool bRelative) override;
	virtual ECircuitTestChange		GetTestChange(void) override;
	virtual bool					ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason) override;
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) override;

			const char*				GetContents(void) const;

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter) override;
	static	bool					ReadContents(CProgrammableLogic* pcLogic, const char* szContents);
};


#endif // __PROGRAMMABLE_LOGIC_VIEW_H__

