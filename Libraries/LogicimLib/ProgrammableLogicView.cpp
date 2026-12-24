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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/FileUtil.h"
#include "MicroprocessorLib/GroupPins.h"
#include "MicroprocessorLib/JedecFile.h"
#include "MicroprocessorLib/ProgrammableLogic.h"
#include "ProgrammableLogicView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CProgrammableLogicView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole			asRoles[PLR_Count];
	size					uiRoles;
	CProgrammableLogic*		pcLogic;

	uiRoles = CProgrammableLogic::GetRoles(asRoles);
	pcLogic = &OTMalloc<CProgrammableLogic>(pcSimulation, mszName.Text(), OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	ReadOwnContents(pcLogic);
	return pcLogic;
}


//////////////////////////////////////////////////////////////////////////
//
// False if the JEDEC file can't be read or isn't one of a 16V8's.
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::ReadContents(CIntegratedCircuit* pcChip, const char* szContents)
{
	CFileUtil	cFileUtil;
	CJedecFile	cProgram;
	char*		szText;
	size		uiSize;
	bool		bResult;

	szText = cFileUtil.Exists(szContents) ? (char*)cFileUtil.ReadAll(szContents, &uiSize) : NULL;
	if (szText == NULL)
	{
		return false;
	}
	cProgram.Init();
	bResult = cProgram.Read(szText, uiSize) && ((CProgrammableLogic*)pcChip)->SetProgram(&cProgram);
	cProgram.Kill();
	free(szText);
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CProgrammableLogicView::GetType(void) { return PROGRAMMABLE_LOGIC_TYPE; }
const char* CProgrammableLogicView::GetXMLName(void) const { return "ProgrammableLogic"; }
ELogicBlockKind CProgrammableLogicView::GetBlockKind(void) const { return LBK_ProgrammableLogic; }
const char* CProgrammableLogicView::GetPartType(void) const { return "ATF16V8"; }
const char* CProgrammableLogicView::GetDescription(void) const { return "Programmable Logic"; }
const char* CProgrammableLogicView::GetPartNumber(void) const { return "ATF16V8"; }

