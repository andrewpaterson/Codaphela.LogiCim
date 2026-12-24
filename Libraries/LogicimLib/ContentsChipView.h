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
#ifndef __CONTENTS_CHIP_VIEW_H__
#define __CONTENTS_CHIP_VIEW_H__
#include "ChipBlockView.h"


//One real chip that holds what's in a file, its contents: a GAL's program or an SD card.  The file is read as it's simulated,
//and its path is as a memory's is (see CMemoryView).  With none, or one that can't be read, the chip is as it's made.
class CContentsChipView : public CChipBlockView
{
CONSTRUCTABLE(CContentsChipView);
protected:
	CChars	mszContents;

public:
	//noinspection LongParameterList: every IC view's Init has the first six; the rest that could be grouped are in psLayout.
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szContents, SLogicBlockLayout* psLayout = NULL);
	virtual void					Kill(void) override;

	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit) override;
	virtual bool					LoadXML(CMarkupTag* pcTag) override;
	virtual void					ChangeFilePaths(const char* szDirectory, bool bRelative) override;
	virtual ECircuitTestChange		GetTestChange(void) override;
	virtual bool					ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason) override;

			const char*				GetContents(void) const;

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter) override;
			void					ReadOwnContents(CIntegratedCircuit* pcChip);
	virtual	bool					ReadContents(CIntegratedCircuit* pcChip, const char* szContents) =0;
};


#endif // __CONTENTS_CHIP_VIEW_H__

