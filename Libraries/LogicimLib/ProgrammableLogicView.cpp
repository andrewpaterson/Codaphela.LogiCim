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
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/GroupPins.h"
#include "MicroprocessorLib/JedecFile.h"
#include "MicroprocessorLib/ProgrammableLogic.h"
#include "CircuitTest.h"
#include "ComponentProperties.h"
#include "ProjectFile.h"
#include "ProgrammableLogicView.h"


//////////////////////////////////////////////////////////////////////////
//
// szContents may be NULL or empty for none.
//
//////////////////////////////////////////////////////////////////////////
//noinspection LongParameterList: every IC view's Init has the first six.
void CProgrammableLogicView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szContents, SLogicBlockLayout* psLayout)
{
	CChipBlockView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, psLayout);
	mszContents.Init(szContents);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CProgrammableLogicView::Kill(void)
{
	mszContents.Kill();
	CChipBlockView::Kill();
}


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
	if (!mszContents.Empty() && !ReadContents(pcLogic, mszContents.Text()))
	{
		gcLogger.Error2(__METHOD__, " Programmable logic [", mszName.Text(), "]'s contents [", mszContents.Text(), "] couldn't be read.", NULL);
	}
	return pcLogic;
}


//////////////////////////////////////////////////////////////////////////
//
// The chip programmed from the JEDEC file.  False if it can't be read or
// isn't one of a 16V8's.
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::ReadContents(CProgrammableLogic* pcLogic, const char* szContents)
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
	bResult = cProgram.Read(szText, uiSize) && pcLogic->SetProgram(&cProgram);
	cProgram.Kill();
	free(szText);
	return bResult;
}


ECircuitTestChange CProgrammableLogicView::GetTestChange(void) { return CTC_Contents; }


//////////////////////////////////////////////////////////////////////////
//
// It's programmed from another file for a test.
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	if (psPart->szContents.Empty() || (psPart->iResetTime >= 0))
	{
		pszReason->Append("programmable logic needs contents and no reset time");
		return false;
	}
	if (!ReadContents((CProgrammableLogic*)pcComponent, psPart->szContents.Text()))
	{
		pszReason->AppendList("its contents ", psPart->szContents.Text(), " couldn't be read", NULL);
		return false;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CProgrammableLogicView::ChangeFilePaths(const char* szDirectory, bool bRelative) { ChangeFilePath(&mszContents, szDirectory, bRelative); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CProgrammableLogicView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CChipBlockView::SaveXMLAttributes(pcWriter);
	if (!mszContents.Empty())
	{
		pcWriter->Attribute("contents", mszContents.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::LoadXML(CMarkupTag* pcTag)
{
	if (!CChipBlockView::LoadXML(pcTag))
	{
		return false;
	}
	mszContents.Init(pcTag->GetStringAttribute("contents"));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CProgrammableLogicView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CChipBlockView::GetProperties(pcProperties, psContext);
	pcProperties->AddText("contents", mszContents.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	mszContents.Init(pcProperties->GetText("contents", ""));
	return CChipBlockView::InitFromProperties(x, y, eRotation, pcProperties, psContext);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new with no contents.
//
//////////////////////////////////////////////////////////////////////////
bool CProgrammableLogicView::InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit)
{
	mszContents.Init();
	return CChipBlockView::InitIntegratedCircuit(psIntegratedCircuit);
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
const char* CProgrammableLogicView::GetContents(void) const { return mszContents.Text(); }

