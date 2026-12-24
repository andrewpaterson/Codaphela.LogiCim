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
#include "BaseLib/Logger.h"
#include "CircuitTest.h"
#include "ComponentProperties.h"
#include "ProjectFile.h"
#include "ContentsChipView.h"


//////////////////////////////////////////////////////////////////////////
//
// szContents may be NULL or empty for none.
//
//////////////////////////////////////////////////////////////////////////
//noinspection LongParameterList: every IC view's Init has the first six.
void CContentsChipView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szContents, SLogicBlockLayout* psLayout)
{
	CChipBlockView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, psLayout);
	mszContents.Init(szContents);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContentsChipView::Kill(void)
{
	mszContents.Kill();
	CChipBlockView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The chip as it's made, with its contents if it has any.
//
//////////////////////////////////////////////////////////////////////////
void CContentsChipView::ReadOwnContents(CIntegratedCircuit* pcChip)
{
	if (!mszContents.Empty() && !ReadContents(pcChip, mszContents.Text()))
	{
		gcLogger.Error2(__METHOD__, " Chip [", mszName.Text(), "]'s contents [", mszContents.Text(), "] couldn't be read.", NULL);
	}
}


ECircuitTestChange CContentsChipView::GetTestChange(void) { return CTC_Contents; }


//////////////////////////////////////////////////////////////////////////
//
// It has another file's for a test.
//
//////////////////////////////////////////////////////////////////////////
bool CContentsChipView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	if (psPart->szContents.Empty() || (psPart->iResetTime >= 0))
	{
		pszReason->Append("it needs contents and no reset time");
		return false;
	}
	if (!ReadContents((CIntegratedCircuit*)pcComponent, psPart->szContents.Text()))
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
void CContentsChipView::ChangeFilePaths(const char* szDirectory, bool bRelative) { ChangeFilePath(&mszContents, szDirectory, bRelative); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CContentsChipView::SaveXMLAttributes(CXMLWriter* pcWriter)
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
bool CContentsChipView::LoadXML(CMarkupTag* pcTag)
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
void CContentsChipView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CChipBlockView::GetProperties(pcProperties, psContext);
	pcProperties->AddText("contents", mszContents.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CContentsChipView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	mszContents.Init(pcProperties->GetText("contents", ""));
	return CChipBlockView::InitFromProperties(x, y, eRotation, pcProperties, psContext);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new with no contents.
//
//////////////////////////////////////////////////////////////////////////
bool CContentsChipView::InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit)
{
	mszContents.Init();
	return CChipBlockView::InitIntegratedCircuit(psIntegratedCircuit);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CContentsChipView::GetContents(void) const { return mszContents.Text(); }

