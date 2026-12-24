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
#ifndef __MEMORY_VIEW_H__
#define __MEMORY_VIEW_H__
#include "LogicBlockView.h"
#include "MemoryParts.h"


#define MEMORY_VIEW_PLACED_PART		"IS61WV5128FBLL-10"


class CMemoryChip;


//A real memory (see SMemoryPart), an SRAM or a flash, drawn as a block with its description at the top and its part
//number at the bottom: its address and data are each one port, or a pin for each bit.  A part number there's no row for
//is kept, so it's saved as it was, but draws an empty box and can't be simulated.
//
//Its contents are a file of bytes from address zero, read as it's simulated, or none.  The view has the file's full path;
//a circuit's file has it relative to its own folder (see ChangeFilePaths).  A file that can't be read is an error, and the
//memory is as it would be with none.
class CMemoryView : public CLogicBlockView
{
CONSTRUCTABLE(CMemoryView);
protected:
	CChars			mszPartNumber;
	SMemoryPart*	mpsPart;
	CChars			mszContents;

public:
	//noinspection LongParameterList: every IC view's Init has the first six; the rest that could be grouped are in psLayout.
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szPartNumber, const char* szContents, SLogicBlockLayout* psLayout);
	virtual void					Kill(void) override;

	virtual const char*				GetType(void) override;
	virtual void					AppendPartName(CChars* pszDest) override;
	virtual const char*				GetXMLName(void) const override;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext) override;
	virtual bool					InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit) override;
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts) override;
	virtual bool					LoadXML(CMarkupTag* pcTag) override;
	virtual void					ChangeFilePaths(const char* szDirectory, bool bRelative) override;
	virtual ECircuitTestChange		GetTestChange(void) override;
	virtual bool					ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason) override;
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) override;

	virtual const char*				GetPartType(void) const override;
	virtual bool					HasFamily(void) const override;
			SMemoryPart*			GetPart(void) const;
			const char*				GetPartNumber(void) const;
			const char*				GetContents(void) const;

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter) override;
	virtual	bool					CanHaveBuses(void) const override;
	static	bool					ReadContents(CMemoryChip* pcMemory, const char* szContents);
};


#endif // __MEMORY_VIEW_H__

