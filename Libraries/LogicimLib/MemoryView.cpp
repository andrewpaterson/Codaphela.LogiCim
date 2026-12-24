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
#include "MicroprocessorLib/MemoryChip.h"
#include "ComponentProperties.h"
#include "ComponentPlacement.h"
#include "ProjectFile.h"
#include "MemoryView.h"


//////////////////////////////////////////////////////////////////////////
//
// szContents may be NULL or empty for none.
//
//////////////////////////////////////////////////////////////////////////
void CMemoryView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szPartNumber, const char* szContents, SLogicBlockLayout* psLayout)
{
	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	mszPartNumber.Init(szPartNumber);
	mszContents.Init(szContents);
	mszPinLayout.Init(psLayout->szPinLayout);
	mpsPart = FindMemoryPart(szPartNumber);

	meKind = LBK_Memory;
	GetDefaultParams(meKind, &msParams);
	msParams.iPinSpacing = psLayout->iPinSpacing;
	msParams.Set(LBF_Buses, !psLayout->bSinglePins);
	if (CanHaveBuses())
	{
		msParams.iBits = mpsPart->iAddressBits;
		ClampParams(meKind, &msParams);
		CreatePartBlock(mpsPart->szDescription, mpsPart->szPartNumber);
	}
	else
	{
		ClampParams(meKind, &msParams);
		mcShapes.AddRectangle(LOGIC_BLOCK_LEFT, -LOGIC_BLOCK_MARGIN, LOGIC_BLOCK_RIGHT, LOGIC_BLOCK_MARGIN, true, true);
		mcShapes.AddText((LOGIC_BLOCK_LEFT + LOGIC_BLOCK_RIGHT) / 2.0, 0, mszPartNumber.Text(), CF_SansSerifBold, LOGIC_BLOCK_FONT_SIZE, TA_Centre);
	}
	CreatePowerPortViews();
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CMemoryView::Kill(void)
{
	mszContents.Kill();
	mszPartNumber.Kill();
	CLogicBlockView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CMemoryView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole		asRoles[MCR_Count];
	size				uiRoles;
	SMemoryChipTimes	sTimes;
	CMemoryChip*		pcMemory;

	if (mpsPart == NULL)
	{
		gcLogger.Error2(__METHOD__, " There is no memory part [", mszPartNumber.Text(), "] to simulate [", mszName.Text(), "].", NULL);
		return NULL;
	}
	uiRoles = CMemoryChip::GetRoles(asRoles, (size)mpsPart->iAddressBits);
	sTimes.Init(mpsPart->fAddressAccess, mpsPart->fChipEnableAccess, mpsPart->fOutputEnableAccess, mpsPart->fChipDisable, mpsPart->fOutputDisable, mpsPart->fWriteDisable);
	pcMemory = &OTMalloc<CMemoryChip>(pcSimulation, mszName.Text(), OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily), mpsPart->bFlash, &sTimes);
	pcMemory->SetWriteTimes(&mpsPart->sWrite);
	if (!mszContents.Empty() && !ReadContents(pcMemory, mszContents.Text()))
	{
		gcLogger.Error2(__METHOD__, " Memory [", mszName.Text(), "]'s contents [", mszContents.Text(), "] couldn't be read.", NULL);
	}
	return pcMemory;
}


//////////////////////////////////////////////////////////////////////////
//
// The file's bytes into the memory from address zero.  False if it can't be
// read.
//
//////////////////////////////////////////////////////////////////////////
bool CMemoryView::ReadContents(CMemoryChip* pcMemory, const char* szContents)
{
	CFileUtil	cFileUtil;
	uint8*		puiContents;
	size		uiSize;

	puiContents = cFileUtil.Exists(szContents) ? (uint8*)cFileUtil.ReadAll(szContents, &uiSize) : NULL;
	if (puiContents == NULL)
	{
		return false;
	}
	pcMemory->SetContents(puiContents, uiSize);
	free(puiContents);
	return true;
}


ECircuitTestChange CMemoryView::GetTestChange(void) { return CTC_Contents; }


//////////////////////////////////////////////////////////////////////////
//
// The memory holds another file for a test.
//
//////////////////////////////////////////////////////////////////////////
bool CMemoryView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	if (psPart->szContents.Empty() || (psPart->iResetTime >= 0))
	{
		pszReason->Append("a memory needs contents and no reset time");
		return false;
	}
	if (!ReadContents((CMemoryChip*)pcComponent, psPart->szContents.Text()))
	{
		pszReason->AppendList("its contents ", psPart->szContents.Text(), " couldn't be read", NULL);
		return false;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The contents' path from the folder, or in full from it.  Saved with
// slashes, which every system reads.
//
//////////////////////////////////////////////////////////////////////////
void CMemoryView::ChangeFilePaths(const char* szDirectory, bool bRelative)
{
	ChangeFilePath(&mszContents, szDirectory, bRelative);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CMemoryView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("partNumber", mszPartNumber.Text());
	if (!mszContents.Empty())
	{
		pcWriter->Attribute("contents", mszContents.Text());
	}
	SaveXMLLayout(pcWriter);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: checks and makes the chip as CResetSupervisorView's does, but what it reads and checks is its own.
bool CMemoryView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	SLogicBlockLayout		sLayout;
	const char*				szPartNumber;

	if (!LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit))
	{
		return false;
	}
	szPartNumber = pcTag->GetStringAttribute("partNumber");
	if (StrEmpty(szPartNumber))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a partNumber.", NULL);
	}
	sLayout.LoadXML(pcTag);
	Init(sIntegratedCircuit.x, sIntegratedCircuit.y, sIntegratedCircuit.eRotation, sIntegratedCircuit.szName, sIntegratedCircuit.szFamily, sIntegratedCircuit.bExplicitPowerPorts, szPartNumber, pcTag->GetStringAttribute("contents"), &sLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its part, one of those there's a row for (its own as it was given,
// its package and all), and its contents' file, after its name and power.
//
//////////////////////////////////////////////////////////////////////////
void CMemoryView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CArrayChars	aszParts;
	size		i;

	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	aszParts.Init();
	if (mpsPart == NULL)
	{
		aszParts.Add(mszPartNumber.Text());
	}
	for (i = 0; i < NumMemoryParts(); i++)
	{
		aszParts.Add((GetMemoryPart(i) == mpsPart) ? mszPartNumber.Text() : GetMemoryPart(i)->szPartNumber);
	}
	pcProperties->AddChoice("partNumber", &aszParts, mszPartNumber.Text());
	aszParts.Kill();
	pcProperties->AddText("contents", mszContents.Text());
	AddLayoutProperties(pcProperties);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CMemoryView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SLogicBlockLayout	sLayout;

	GetLayoutFromProperties(pcProperties, &sLayout);
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("family", PLACED_FAMILY), pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts), pcProperties->GetText("partNumber", ""), pcProperties->GetText("contents", ""), &sLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
// Placed new as MEMORY_VIEW_PLACED_PART, with no contents.
//
//////////////////////////////////////////////////////////////////////////
bool CMemoryView::InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit)
{
	SLogicBlockLayout	sLayout;

	sLayout.Init();
	Init(psIntegratedCircuit->x, psIntegratedCircuit->y, psIntegratedCircuit->eRotation, psIntegratedCircuit->szName, psIntegratedCircuit->szFamily, psIntegratedCircuit->bExplicitPowerPorts, MEMORY_VIEW_PLACED_PART, NULL, &sLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CMemoryView::GetType(void) { return "Memory"; }
const char* CMemoryView::GetXMLName(void) const { return "Memory"; }
void CMemoryView::AppendPartName(CChars* pszDest) { pszDest->Append(mszPartNumber.Text()); }
bool CMemoryView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts) { return CIntegratedCircuitView::InitPlaced(x, y, eRotation, pcCircuit, pcFonts); }
const char* CMemoryView::GetPartType(void) const { return (mpsPart != NULL) ? mpsPart->szLevels : NULL; }
bool CMemoryView::HasFamily(void) const { return false; }
SMemoryPart* CMemoryView::GetPart(void) const { return mpsPart; }
const char* CMemoryView::GetPartNumber(void) const { return mszPartNumber.Text(); }
const char* CMemoryView::GetContents(void) const { return mszContents.Text(); }
bool CMemoryView::CanHaveBuses(void) const { return mpsPart != NULL; }

