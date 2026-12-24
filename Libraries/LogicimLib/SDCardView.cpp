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
#include "MicroprocessorLib/SDCard.h"
#include "SDCardView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CSDCardView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole	asRoles[SDCR_Count];
	size			uiRoles;
	CSDCard*		pcCard;

	uiRoles = CSDCard::GetRoles(asRoles);
	pcCard = &OTMalloc<CSDCard>(pcSimulation, mszName.Text(), OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	ReadOwnContents(pcCard);
	return pcCard;
}


//////////////////////////////////////////////////////////////////////////
//
// False for a file that isn't there or is empty.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: as CMemoryView's, but the two chips share no class that has SetContents, and a card can't be empty.
bool CSDCardView::ReadContents(CIntegratedCircuit* pcChip, const char* szContents)
{
	CFileUtil	cFileUtil;
	uint8*		puiBytes;
	size		uiSize;

	puiBytes = cFileUtil.Exists(szContents) ? (uint8*)cFileUtil.ReadAll(szContents, &uiSize) : NULL;
	if (puiBytes == NULL)
	{
		return false;
	}
	((CSDCard*)pcChip)->SetContents(puiBytes, uiSize);
	free(puiBytes);
	return uiSize != 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSDCardView::GetType(void) { return SD_CARD_TYPE; }
const char* CSDCardView::GetXMLName(void) const { return "SDCard"; }
ELogicBlockKind CSDCardView::GetBlockKind(void) const { return LBK_SDCard; }
const char* CSDCardView::GetPartType(void) const { return SD_CARD_TYPE; }
const char* CSDCardView::GetDescription(void) const { return "Card Socket"; }
const char* CSDCardView::GetPartNumber(void) const { return SD_CARD_TYPE; }

