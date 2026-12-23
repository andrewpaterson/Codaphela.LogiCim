/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela KicadImporterLib

Codaphela KicadImporterLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela KicadImporterLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela KicadImporterLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include <math.h>
#include "BaseLib/StringHelper.h"
#include "BaseLib/PointerFunctions.h"
#include "LogicimLib/TunnelView.h"
#include "LogicimLib/SplitterView.h"
#include "LogicimLib/TraceAutoConnector.h"
#include "KicadLib/KicadSchemPoint.h"
#include "KicadSchemLogicimBuses.h"


//Past any line's number, so a long run of digits in a name doesn't overflow.
#define KICAD_SCHEM_LOGICIM_MAX_LINE	1000000


//////////////////////////////////////////////////////////////////////////
//
// Adds to pcModel's circuit, counting what it adds in psCounts.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::Init(CKicadSchemNetlist* pcNetlist, CCircuitFonts* pcFonts, CKicadSchemLogicimModel* pcModel, SKicadSchemLogicimCounts* psCounts)
{
	mpcNetlist = pcNetlist;
	mpcFonts = pcFonts;
	mpcModel = pcModel;
	mpsCounts = psCounts;
	masSplitters.Init();
	masSplitterPairs.Init();
	masPorts.Init();
	mapcPortLines.Init();
	mapcMadeSubnets.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::Kill(void)
{
	size				i;
	CKicadSchemSubnet*	pcSubnet;

	for (i = 0; i < mapcMadeSubnets.NumElements(); i++)
	{
		pcSubnet = mapcMadeSubnets.GetPtr(i);
		SafeKill(pcSubnet);
	}
	mapcMadeSubnets.Kill();
	mapcPortLines.Kill();
	masPorts.Kill();
	masSplitterPairs.Kill();
	masSplitters.Kill();
	mpsCounts = NULL;
	mpcModel = NULL;
	mpcFonts = NULL;
	mpcNetlist = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBuses(void)
{
	size	i;

	for (i = 0; i < mpcNetlist->NumBuses(); i++)
	{
		AddBus(mpcNetlist->GetBus(i));
	}
	AddLabelledPorts();
}


//////////////////////////////////////////////////////////////////////////
//
// The way from a tap's bus point to its wire point, across the bus (a
// TRACE_DIRECTION): East or West for a bus going up and down, South or
// North for one going across.
//
//////////////////////////////////////////////////////////////////////////
static int GetKicadSchemTapSide(SKicadSchemBusTap* psTap)
{
	if (psTap->bVertical)
	{
		return (psTap->sWirePoint.x >= psTap->sBusPoint.x) ? TRACE_DIRECTION_EAST : TRACE_DIRECTION_WEST;
	}
	return (psTap->sWirePoint.y >= psTap->sBusPoint.y) ? TRACE_DIRECTION_SOUTH : TRACE_DIRECTION_NORTH;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static float64 GetKicadSchemTapAlong(SKicadSchemBusTap* psTap)
{
	return psTap->bVertical ? psTap->sBusPoint.y : psTap->sBusPoint.x;
}


//////////////////////////////////////////////////////////////////////////
//
// Where the bus is across the way it runs at the tap.
//
//////////////////////////////////////////////////////////////////////////
static float64 GetKicadSchemTapAcross(SKicadSchemBusTap* psTap)
{
	return psTap->bVertical ? psTap->sBusPoint.x : psTap->sBusPoint.y;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the tap goes before the other: by side, then where the bus is
// across, then along it.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemTapBefore(SKicadSchemBusTap* psTap, SKicadSchemBusTap* psOther)
{
	if (psTap->bVertical != psOther->bVertical)
	{
		return psTap->bVertical;
	}
	if (GetKicadSchemTapSide(psTap) != GetKicadSchemTapSide(psOther))
	{
		return GetKicadSchemTapSide(psTap) < GetKicadSchemTapSide(psOther);
	}
	if (fabs(GetKicadSchemTapAcross(psTap) - GetKicadSchemTapAcross(psOther)) > KICAD_SCHEM_POINT_TOLERANCE)
	{
		return GetKicadSchemTapAcross(psTap) < GetKicadSchemTapAcross(psOther);
	}
	return GetKicadSchemTapAlong(psTap) < GetKicadSchemTapAlong(psOther);
}


//Orders a bus's taps, by index, as IsKicadSchemTapBefore does.
struct SKicadSchemTapOrder
{
	CKicadSchemBus*	pcBus;

	bool	IsBefore(size uiTap, size uiOther);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemTapOrder::IsBefore(size uiTap, size uiOther)
{
	return IsKicadSchemTapBefore(pcBus->GetTap(uiTap), pcBus->GetTap(uiOther));
}


//////////////////////////////////////////////////////////////////////////
//
// The bus's taps of its members, sorted (see IsKicadSchemTapBefore), but
// not those of a port's lines (see AddBusPort).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::SortBusTaps(CKicadSchemBus* pcBus, CArraySize* pauiTaps)
{
	size					i;
	SKicadSchemBusTap*		psTap;
	SKicadSchemTapOrder		sOrder;

	sOrder.pcBus = pcBus;
	for (i = 0; i < pcBus->NumTaps(); i++)
	{
		psTap = pcBus->GetTap(i);
		if ((pcBus->GetMemberIndex(psTap->pcMember->GetNet()->GetName()) != ARRAY_ELEMENT_NOT_FOUND) && (mapcPortLines.Find(psTap->pcMember) == ARRAY_ELEMENT_NOT_FOUND))
		{
			pauiTaps->InsertInOrder(i, &sOrder);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A splitter for each run of the bus's taps on one side of it and for each
// chip's port on some of its members, and a tunnel at each of its labels
// if its name is on another bus too.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBus(CKicadSchemBus* pcBus)
{
	CArraySize	auiTaps;
	size		i;

	if (pcBus->NumMembers() == 0)
	{
		return;
	}

	AddBusTunnels(pcBus);
	auiTaps.Init();
	SortBusTaps(pcBus, &auiTaps);
	AddPinSplitters(pcBus, &auiTaps);
	AddRunSplitters(pcBus, &auiTaps);
	auiTaps.Kill();
	for (i = 0; i < masPorts.NumElements(); i++)
	{
		if (masPorts.Get(i)->pcBus == pcBus)
		{
			AddBusPortSplitter(masPorts.Get(i));
		}
	}
	AddBusLineTunnels(pcBus);
}


//////////////////////////////////////////////////////////////////////////
//
// A tunnel at each of the bus's labels if its name is on another bus too.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusTunnels(CKicadSchemBus* pcBus)
{
	size				i;
	size				uiNamed;
	CKicadSchemLabel*	pcLabel;
	CTunnelView*		pcTunnel;
	size				uiItem;

	uiNamed = 0;
	if (pcBus->GetName() != NULL)
	{
		for (i = 0; i < mpcNetlist->NumBuses(); i++)
		{
			if ((mpcNetlist->GetBus(i)->GetName() != NULL) && (StringCompare(mpcNetlist->GetBus(i)->GetName(), pcBus->GetName()) == 0))
			{
				uiNamed++;
			}
		}
	}
	if (uiNamed <= 1)
	{
		return;
	}
	for (i = 0; i < pcBus->NumLabels(); i++)
	{
		pcLabel = pcBus->GetLabel(i);
		pcTunnel = NewMalloc<CTunnelView>();
		pcTunnel->Init(0, 0, GetKicadSchemRotation(ROT_East, pcLabel->GetAngle()), pcBus->GetName(), false, mpcFonts);
		uiItem = mpcModel->AddItem(pcTunnel, KSLIK_Tunnel, pcLabel->GetPosition(), pcTunnel->GetPortView((size)0), NULL);
		mpcModel->AddTerminal(pcBus->GetSubnet(), pcLabel->GetPosition(), pcTunnel->GetPortView((size)0), uiItem, true);
		mpsCounts->uiTunnels++;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The sorted taps wired to a component's pins: one splitter for each
// component and way its pins face (one end for each bit, so a member
// twice starts another), beside it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddPinSplitters(CKicadSchemBus* pcBus, CArraySize* pauiTaps)
{
	CArrayTemplatePtr<CPortView>	apcGrouped;
	CArraySize						auiRun;
	CArraySize						auiUsed;
	size							i;
	size							j;
	size							uiMember;
	CPortView*						pcPin;
	CPortView*						pcOtherPin;
	SKicadSchemBusTap*				psTap;
	SKicadSchemBusTap*				psFirst;

	apcGrouped.Init();
	for (i = 0; i < pauiTaps->NumElements(); i++)
	{
		apcGrouped.Add(GetTapPin(pcBus->GetTap(pauiTaps->GetValue(i))));
	}
	auiRun.Init();
	auiUsed.Init();
	for (i = 0; i < pauiTaps->NumElements(); i++)
	{
		pcPin = apcGrouped.GetPtr(i);
		if (pcPin == NULL)
		{
			continue;
		}
		auiRun.ReInit();
		auiUsed.ReInit();
		for (j = i; j < pauiTaps->NumElements(); j++)
		{
			pcOtherPin = apcGrouped.GetPtr(j);
			if ((pcOtherPin == NULL) || (pcOtherPin->GetOwner() != pcPin->GetOwner()) || (CTraceAutoConnector::GetPortFacing(pcOtherPin) != CTraceAutoConnector::GetPortFacing(pcPin)))
			{
				continue;
			}
			psTap = pcBus->GetTap(pauiTaps->GetValue(j));
			uiMember = pcBus->GetMemberIndex(psTap->pcMember->GetNet()->GetName());
			if (auiUsed.Find(uiMember) != ARRAY_ELEMENT_NOT_FOUND)
			{
				continue;
			}
			auiRun.Add(pauiTaps->GetValue(j));
			auiUsed.Add(uiMember);
			apcGrouped.SetPtr(j, NULL);
		}
		psFirst = pcBus->GetTap(auiRun.GetValue(0));
		AddBusSplitter(pcBus, &auiRun, GetKicadSchemTapSide(psFirst));
	}
	auiUsed.Kill();
	auiRun.Kill();
	apcGrouped.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The sorted taps wired to no component's pin, in runs: the same side of
// the same piece of the bus, each tap no more than two entries' spacing
// from the last, and no member twice.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddRunSplitters(CKicadSchemBus* pcBus, CArraySize* pauiTaps)
{
	CArraySize			auiRest;
	CArraySize			auiRun;
	CArraySize			auiUsed;
	size				i;
	SKicadSchemBusTap*	psTap;
	SKicadSchemBusTap*	psLast;

	auiRest.Init();
	for (i = 0; i < pauiTaps->NumElements(); i++)
	{
		if (GetTapPin(pcBus->GetTap(pauiTaps->GetValue(i))) == NULL)
		{
			auiRest.Add(pauiTaps->GetValue(i));
		}
	}
	auiRun.Init();
	auiUsed.Init();
	for (i = 0; i < auiRest.NumElements(); i++)
	{
		psTap = pcBus->GetTap(auiRest.GetValue(i));
		if (auiRun.NumElements() > 0)
		{
			psLast = pcBus->GetTap(auiRun.GetValue(auiRun.NumElements() - 1));
			if ((psTap->bVertical != psLast->bVertical) || (GetKicadSchemTapSide(psTap) != GetKicadSchemTapSide(psLast)) ||
				(fabs(GetKicadSchemTapAcross(psTap) - GetKicadSchemTapAcross(psLast)) > KICAD_SCHEM_POINT_TOLERANCE) || (GetKicadSchemTapAlong(psTap) - GetKicadSchemTapAlong(psLast) > 2 * KICAD_SCHEM_LOGICIM_GRID + KICAD_SCHEM_POINT_TOLERANCE) ||
				(auiUsed.Find(pcBus->GetMemberIndex(psTap->pcMember->GetNet()->GetName())) != ARRAY_ELEMENT_NOT_FOUND))
			{
				AddBusSplitter(pcBus, &auiRun, GetKicadSchemTapSide(psLast));
				auiRun.ReInit();
				auiUsed.ReInit();
			}
		}
		auiRun.Add(auiRest.GetValue(i));
		auiUsed.Add(pcBus->GetMemberIndex(psTap->pcMember->GetNet()->GetName()));
	}
	if (auiRun.NumElements() > 0)
	{
		psLast = pcBus->GetTap(auiRun.GetValue(auiRun.NumElements() - 1));
		AddBusSplitter(pcBus, &auiRun, GetKicadSchemTapSide(psLast));
	}
	auiUsed.Kill();
	auiRun.Kill();
	auiRest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The first component pin the tap's member is wired to (not a tunnel's,
// supply's or splitter's), NULL if none.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CKicadSchemLogicimBuses::GetTapPin(SKicadSchemBusTap* psTap)
{
	return GetComponentPin(psTap->pcMember, NULL, TRACE_DIRECTION_NONE);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the terminal is a component's pin: not a bus's, a tunnel's,
// supply's or splitter's.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::IsComponentPin(SKicadSchemLogicimTerminal* psTerminal)
{
	SKicadSchemLogicimItem*		psItem;

	if (psTerminal->bBus)
	{
		return false;
	}
	psItem = mpcModel->GetItem(psTerminal->uiItem);
	return (psItem->pcPort == NULL) && (psItem->eKind != KSLIK_Splitter);
}


//////////////////////////////////////////////////////////////////////////
//
// The first component pin (see IsComponentPin) the subnet is wired to, on
// pcOwner and facing iFacing (a TRACE_DIRECTION) unless they're NULL and
// TRACE_DIRECTION_NONE.  NULL if none.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CKicadSchemLogicimBuses::GetComponentPin(CKicadSchemSubnet* pcSubnet, CComponentView* pcOwner, int iFacing)
{
	size							i;
	SKicadSchemLogicimTerminal*		psTerminal;

	for (i = mpcModel->FirstSubnetTerminal(pcSubnet); i != ARRAY_ELEMENT_NOT_FOUND; i = mpcModel->NextSubnetTerminal(i))
	{
		psTerminal = mpcModel->GetTerminal(i);
		if (IsComponentPin(psTerminal) &&
			((pcOwner == NULL) || (psTerminal->pcPortView->GetOwner() == pcOwner)) &&
			((iFacing == TRACE_DIRECTION_NONE) || (CTraceAutoConnector::GetPortFacing(psTerminal->pcPortView) == iFacing)))
		{
			return psTerminal->pcPortView;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether one of the subnet's terminals is a tunnel's.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::HasTunnel(CKicadSchemSubnet* pcSubnet)
{
	size							i;
	SKicadSchemLogicimTerminal*		psTerminal;

	for (i = mpcModel->FirstSubnetTerminal(pcSubnet); i != ARRAY_ELEMENT_NOT_FOUND; i = mpcModel->NextSubnetTerminal(i))
	{
		psTerminal = mpcModel->GetTerminal(i);
		if (mpcModel->GetItem(psTerminal->uiItem)->eKind == KSLIK_Tunnel)
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The component pins' terminals (see IsComponentPin) the run's taps'
// members are wired to, tap by tap.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::GetTapPinTerminals(CKicadSchemBus* pcBus, CArraySize* pauiTaps, CArrayTemplatePtr<SKicadSchemLogicimTerminal>* papsTerminals)
{
	size							i;
	size							j;
	SKicadSchemBusTap*				psTap;
	SKicadSchemLogicimTerminal*		psTerminal;

	for (i = 0; i < pauiTaps->NumElements(); i++)
	{
		psTap = pcBus->GetTap(pauiTaps->GetValue(i));
		for (j = mpcModel->FirstSubnetTerminal(psTap->pcMember); j != ARRAY_ELEMENT_NOT_FOUND; j = mpcModel->NextSubnetTerminal(j))
		{
			psTerminal = mpcModel->GetTerminal(j);
			if (IsComponentPin(psTerminal))
			{
				papsTerminals->Add(psTerminal);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The way most of the pins face, a TRACE_DIRECTION, TRACE_DIRECTION_NONE
// if there are none.
//
//////////////////////////////////////////////////////////////////////////
static int GetKicadSchemMostFacing(CArrayTemplatePtr<SKicadSchemLogicimTerminal>* papsTerminals)
{
	int		aiFacings[4] = { 0, 0, 0, 0 };
	int		iFacing;
	int		iDirection;
	size	i;

	for (i = 0; i < papsTerminals->NumElements(); i++)
	{
		aiFacings[CTraceAutoConnector::GetPortFacing(papsTerminals->GetPtr(i)->pcPortView)]++;
	}
	iFacing = TRACE_DIRECTION_NONE;
	for (iDirection = 0; iDirection < 4; iDirection++)
	{
		if ((aiFacings[iDirection] > 0) && ((iFacing == TRACE_DIRECTION_NONE) || (aiFacings[iDirection] > aiFacings[iFacing])))
		{
			iFacing = iDirection;
		}
	}
	return iFacing;
}


//////////////////////////////////////////////////////////////////////////
//
// The component most of the pins facing iFacing are on, the first of
// them if more than one has as many.  NULL if no pin faces that way.
//
//////////////////////////////////////////////////////////////////////////
CComponentView* CKicadSchemLogicimBuses::GetMostPinsOwner(CArrayTemplatePtr<SKicadSchemLogicimTerminal>* papsTerminals, int iFacing)
{
	size				i;
	size				j;
	size				uiPins;
	size				uiMost;
	CComponentView*		pcView;
	CComponentView*		pcMost;

	pcMost = NULL;
	uiMost = 0;
	for (i = 0; i < papsTerminals->NumElements(); i++)
	{
		if (CTraceAutoConnector::GetPortFacing(papsTerminals->GetPtr(i)->pcPortView) != iFacing)
		{
			continue;
		}
		pcView = mpcModel->GetItem(papsTerminals->GetPtr(i)->uiItem)->pcView;
		uiPins = 0;
		for (j = 0; j < papsTerminals->NumElements(); j++)
		{
			if ((CTraceAutoConnector::GetPortFacing(papsTerminals->GetPtr(j)->pcPortView) == iFacing) && (mpcModel->GetItem(papsTerminals->GetPtr(j)->uiItem)->pcView == pcView))
			{
				uiPins++;
			}
		}
		if (uiPins > uiMost)
		{
			uiMost = uiPins;
			pcMost = pcView;
		}
	}
	return pcMost;
}


//////////////////////////////////////////////////////////////////////////
//
// The component pins the run's taps' members are wired to, by tap (NULL
// for a tap wired to none), and the way most of them face, a
// TRACE_DIRECTION (TRACE_DIRECTION_NONE if none are).  Each tap's pin is
// the first facing that way on the component most of them are on.
//
//////////////////////////////////////////////////////////////////////////
int CKicadSchemLogicimBuses::GetBusPins(CKicadSchemBus* pcBus, CArraySize* pauiTaps, CArrayTemplatePtr<CPortView>* papcPins)
{
	CArrayTemplatePtr<SKicadSchemLogicimTerminal>	apsTerminals;
	size											i;
	int												iFacing;
	CComponentView*									pcOwner;

	apsTerminals.Init();
	GetTapPinTerminals(pcBus, pauiTaps, &apsTerminals);
	iFacing = GetKicadSchemMostFacing(&apsTerminals);
	pcOwner = (iFacing != TRACE_DIRECTION_NONE) ? GetMostPinsOwner(&apsTerminals, iFacing) : NULL;
	apsTerminals.Kill();

	for (i = 0; i < pauiTaps->NumElements(); i++)
	{
		papcPins->Add((pcOwner != NULL) ? GetComponentPin(pcBus->GetTap(pauiTaps->GetValue(i))->pcMember, pcOwner, iFacing) : NULL);
	}
	return (pcOwner != NULL) ? iFacing : TRACE_DIRECTION_NONE;
}


//Orders a run's taps, by index, by where their pins are along the side (bAlongY when it's an East or West side), the
//taps wired to no pin after them.  If the pins don't face one way (bPinned) the taps keep their order.
struct SKicadSchemSplitterTapOrder
{
	CArrayTemplatePtr<CPortView>*	papcPins;
	bool							bPinned;
	bool							bAlongY;

	bool	IsBefore(size uiTap, size uiOther);
	int32	GetAlong(CPortView* pcPin);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemSplitterTapOrder::IsBefore(size uiTap, size uiOther)
{
	CPortView*	pcPin;
	CPortView*	pcOther;

	pcPin = papcPins->GetPtr(uiTap);
	if (!bPinned || (pcPin == NULL))
	{
		return false;
	}
	pcOther = papcPins->GetPtr(uiOther);
	return (pcOther == NULL) || (GetAlong(pcPin) < GetAlong(pcOther));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
int32 SKicadSchemSplitterTapOrder::GetAlong(CPortView* pcPin)
{
	return bAlongY ? pcPin->GetGridPosition().y : pcPin->GetGridPosition().x;
}


//////////////////////////////////////////////////////////////////////////
//
// The order the splitter's ends go to the run's taps (indices into the
// taps): the order of the taps' pins along the side (bAlongY when it's an
// East or West side) if they're wired to pins (iPinFacing isn't
// TRACE_DIRECTION_NONE), with taps wired to none after them, otherwise the
// taps' order.
//
//////////////////////////////////////////////////////////////////////////
static void OrderKicadSchemSplitterTaps(CArrayTemplatePtr<CPortView>* papcPins, int iPinFacing, bool bAlongY, CArraySize* pauiOrder)
{
	size							i;
	SKicadSchemSplitterTapOrder		sOrder;

	sOrder.papcPins = papcPins;
	sOrder.bPinned = iPinFacing != TRACE_DIRECTION_NONE;
	sOrder.bAlongY = bAlongY;
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pauiOrder->InsertInOrder(i, &sOrder);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// How far apart the splitter's ends are: as far as the pins they're lined
// up with (two grid units for an instance's pins, one for a 74 part's),
// at most KICAD_SCHEM_LOGICIM_SPLITTER_SPACING.
//
//////////////////////////////////////////////////////////////////////////
static int32 GetKicadSchemSplitterSpacing(CArrayTemplatePtr<CPortView>* papcPins, CArraySize* pauiOrder, int iPinFacing, bool bAlongY)
{
	size		i;
	int32		iSpacing;
	int32		iGap;
	CPortView*	pcPrevious;
	CPortView*	pcPin;

	iSpacing = KICAD_SCHEM_LOGICIM_SPLITTER_SPACING;
	for (i = 1; (i < pauiOrder->NumElements()) && (iPinFacing != TRACE_DIRECTION_NONE); i++)
	{
		pcPrevious = papcPins->GetPtr(pauiOrder->GetValue(i - 1));
		pcPin = papcPins->GetPtr(pauiOrder->GetValue(i));
		if ((pcPrevious != NULL) && (pcPin != NULL))
		{
			iGap = bAlongY ? pcPin->GetGridPosition().y - pcPrevious->GetGridPosition().y : pcPin->GetGridPosition().x - pcPrevious->GetGridPosition().x;
			if ((iGap > 0) && (iGap < iSpacing))
			{
				iSpacing = iGap;
			}
		}
	}
	return iSpacing;
}


//Orders a splitter's ends, by index, by where they are along the bus.
struct SKicadSchemSplitterEndOrder
{
	CArrayInt*	paiAlongs;

	bool	IsBefore(int iFan, int iOther);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemSplitterEndOrder::IsBefore(int iFan, int iOther)
{
	return paiAlongs->GetValue(iFan) < paiAlongs->GetValue(iOther);
}


//////////////////////////////////////////////////////////////////////////
//
// The rotation that has a splitter's ends facing iSide (East if none
// does), and where its ends are along the bus (bAlongY: in y), paiAlongs.
// The ends' own order along it if none does.
//
//////////////////////////////////////////////////////////////////////////
static ERotation GetKicadSchemSplitterEndAlongs(int32 iBitWidth, int32 iFanOut, int32 iSpacing, int iSide, bool bAlongY, CArrayInt* paiAlongs)
{
	CSplitterView*	pcSplitter;
	CPortView*		pcEnd;
	ERotation		eRotation;
	int				iDirection;
	int32			iFan;
	SSplitterParams	sSplitter;

	for (iDirection = 0; iDirection < 4; iDirection++)
	{
		eRotation = DirectionToRotation(iDirection);
		pcSplitter = NewMalloc<CSplitterView>();
		sSplitter.Init(iBitWidth, iFanOut);
		sSplitter.iGridSpacing = iSpacing;
		sSplitter.iEndOffset = 0;
		pcSplitter->Init(0, 0, eRotation, "", &sSplitter);
		pcEnd = pcSplitter->GetEndPortView(0);
		if ((pcEnd != NULL) && (CTraceAutoConnector::GetPortFacing(pcEnd) == iSide))
		{
			for (iFan = 0; iFan < iFanOut; iFan++)
			{
				pcEnd = pcSplitter->GetEndPortView(iFan);
				paiAlongs->Add((pcEnd == NULL) ? 0 : (bAlongY ? pcEnd->GetGridPosition().y : pcEnd->GetGridPosition().x));
			}
			SafeKill(pcSplitter);
			return eRotation;
		}
		SafeKill(pcSplitter);
	}
	for (iFan = 0; iFan < iFanOut; iFan++)
	{
		paiAlongs->Add(iFan);
	}
	return ROT_East;
}


//////////////////////////////////////////////////////////////////////////
//
// The rotation that has a splitter's ends facing iSide (East if none
// does), and its ends (fans) in order along the bus.
//
//////////////////////////////////////////////////////////////////////////
static ERotation OrderKicadSchemSplitterEnds(int32 iBitWidth, int32 iFanOut, int32 iSpacing, int iSide, bool bAlongY, CArrayInt* paiFans)
{
	ERotation					eRotation;
	CArrayInt					aiAlongs;
	int32						iFan;
	SKicadSchemSplitterEndOrder	sOrder;

	aiAlongs.Init();
	eRotation = GetKicadSchemSplitterEndAlongs(iBitWidth, iFanOut, iSpacing, iSide, bAlongY, &aiAlongs);
	sOrder.paiAlongs = &aiAlongs;
	for (iFan = 0; iFan < iFanOut; iFan++)
	{
		paiFans->InsertInOrder(iFan, &sOrder);
	}
	aiAlongs.Kill();
	return eRotation;
}


//////////////////////////////////////////////////////////////////////////
//
// The run's taps (pauiTaps, indices into the bus's), with nothing found
// for them yet.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicimBusRun::Init(CKicadSchemBus* pcBus, CArraySize* pauiTaps)
{
	this->pcBus = pcBus;
	this->pauiTaps = pauiTaps;
	apcPins.Init();
	iPinFacing = TRACE_DIRECTION_NONE;
	auiOrder.Init();
	aiFans.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicimBusRun::Kill(void)
{
	aiFans.Kill();
	auiOrder.Kill();
	apcPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size SKicadSchemLogicimBusRun::NumTaps(void) const
{
	return pauiTaps->NumElements();
}


//////////////////////////////////////////////////////////////////////////
//
// The run's uiIndex'th tap.
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemBusTap* SKicadSchemLogicimBusRun::GetTap(size uiIndex)
{
	return pcBus->GetTap(pauiTaps->GetValue(uiIndex));
}


//////////////////////////////////////////////////////////////////////////
//
// The end each of the bus's iBitWidth members goes to (the taps' in the
// run's order, the rest on the end after them), and where the splitter
// goes: the middle of the taps' points on the bus.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemSplitIndices(SKicadSchemLogicimBusRun* psRun, int32 iBitWidth, int32 iFanOut, CArrayInt* paiSplitIndices, SFloat64Vec2* psCentre)
{
	size					i;
	int32					iRestFan;
	SKicadSchemBusTap*		psTap;
	SKicadSchemPointMean	sMean;

	iRestFan = ((size)iFanOut > psRun->NumTaps()) ? psRun->aiFans.GetValue(psRun->NumTaps()) : 0;
	for (i = 0; i < (size)iBitWidth; i++)
	{
		paiSplitIndices->Add(iRestFan);
	}
	sMean.Init();
	for (i = 0; i < psRun->NumTaps(); i++)
	{
		psTap = psRun->GetTap(psRun->auiOrder.GetValue(i));
		paiSplitIndices->SetValue(psRun->pcBus->GetMemberIndex(psTap->pcMember->GetNet()->GetName()), psRun->aiFans.GetValue(i));
		sMean.Add(&psTap->sBusPoint);
	}
	sMean.Get(psCentre);
}


//////////////////////////////////////////////////////////////////////////
//
// A splitter of the whole bus for a run of taps (in order along the bus)
// on the side iSide of it, its ends KICAD_SCHEM_LOGICIM_SPLITTER_SPACING
// apart, or as close as the pins they line up with if those are closer.
// It faces the component pins its members are wired to (the way most of
// them face, see GetBusPins), its ends given to the taps in the order of
// their pins along that side, and is kept beside that component (see
// CKicadSchemLogicimPlacer::PlaceSplitters).  A run wired to no pins faces
// the members as KiCad draws them, its ends in the order of the taps along
// the bus.  The bus's other members go to an end of their own, after the
// taps'.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusSplitter(CKicadSchemBus* pcBus, CArraySize* pauiTaps, int iSide)
{
	SKicadSchemLogicimBusRun	sRun;
	ERotation					eRotation;
	CSplitterView*				pcSplitter;
	CArrayInt					aiSplitIndices;
	int32						iBitWidth;
	int32						iFanOut;
	int32						iSpacing;
	bool						bAlongY;
	size						uiItem;
	SFloat64Vec2				sCentre;
	SSplitterParams				sSplitter;

	iBitWidth = (int32)pcBus->NumMembers();
	iFanOut = (int32)pauiTaps->NumElements() + (((size)iBitWidth > pauiTaps->NumElements()) ? 1 : 0);

	//The pins it goes to decide the way its ends face, and the order its ends go to the taps.
	sRun.Init(pcBus, pauiTaps);
	sRun.iPinFacing = GetBusPins(pcBus, pauiTaps, &sRun.apcPins);
	if (sRun.iPinFacing != TRACE_DIRECTION_NONE)
	{
		iSide = OppositeDirection(sRun.iPinFacing);
	}
	bAlongY = IsDirectionHorizontal(iSide);
	OrderKicadSchemSplitterTaps(&sRun.apcPins, sRun.iPinFacing, bAlongY, &sRun.auiOrder);
	iSpacing = GetKicadSchemSplitterSpacing(&sRun.apcPins, &sRun.auiOrder, sRun.iPinFacing, bAlongY);
	eRotation = OrderKicadSchemSplitterEnds(iBitWidth, iFanOut, iSpacing, iSide, bAlongY, &sRun.aiFans);

	aiSplitIndices.Init();
	GetKicadSchemSplitIndices(&sRun, iBitWidth, iFanOut, &aiSplitIndices, &sCentre);
	pcSplitter = NewMalloc<CSplitterView>();
	sSplitter.Init(iBitWidth, iFanOut);
	sSplitter.iGridSpacing = iSpacing;
	sSplitter.iEndOffset = 0;
	pcSplitter->Init(0, 0, eRotation, "", &sSplitter, aiSplitIndices.GetData());
	aiSplitIndices.Kill();
	uiItem = mpcModel->AddItem(pcSplitter, KSLIK_Splitter, &sCentre, NULL, NULL);
	AddBusSplitterTerminals(&sRun, pcSplitter, uiItem);
	sRun.Kill();
	mpsCounts->uiSplitters++;
}


//////////////////////////////////////////////////////////////////////////
//
// The splitter's start on the bus and its ends on the run's members, and
// its record (see SKicadSchemLogicimSplitter): each end lined up with the
// pin its tap's member is wired to.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusSplitterTerminals(SKicadSchemLogicimBusRun* psRun, CSplitterView* pcSplitter, size uiItem)
{
	SKicadSchemLogicimSplitter*		psSplitter;
	SKicadSchemLogicimSplitterPair*	psPair;
	SKicadSchemBusTap*				psTap;
	CPortView*						pcEnd;
	CPortView*						pcPin;
	size							i;
	size							uiTap;

	psTap = psRun->GetTap(0);
	mpcModel->AddTerminal(psRun->pcBus->GetSubnet(), &psTap->sBusPoint, pcSplitter->GetStartPortView(), uiItem, true);
	psSplitter = masSplitters.Add();
	psSplitter->pcSplitter = pcSplitter;
	psSplitter->iFacing = psRun->iPinFacing;
	psSplitter->iGap = KICAD_SCHEM_LOGICIM_SPLITTER_GAP;
	for (i = 0; i < psRun->NumTaps(); i++)
	{
		if (HasTunnel(psRun->GetTap(i)->pcMember))
		{
			psSplitter->iGap = KICAD_SCHEM_LOGICIM_SPLITTER_TUNNEL_GAP;
		}
	}
	psSplitter->uiFirstPair = masSplitterPairs.NumElements();
	psSplitter->uiNumPairs = 0;
	for (i = 0; i < psRun->NumTaps(); i++)
	{
		uiTap = psRun->auiOrder.GetValue(i);
		psTap = psRun->GetTap(uiTap);
		pcEnd = pcSplitter->GetEndPortView(psRun->aiFans.GetValue(i));
		pcPin = psRun->apcPins.GetPtr(uiTap);
		mpcModel->AddTerminal(psTap->pcMember, &psTap->sWirePoint, pcEnd, uiItem);
		if ((psRun->iPinFacing != TRACE_DIRECTION_NONE) && (pcPin != NULL) && (pcEnd != NULL))
		{
			psPair = masSplitterPairs.Add();
			psPair->pcPin = pcPin;
			psPair->pcEnd = pcEnd;
			psSplitter->uiNumPairs++;
			mpcModel->GetItem(uiItem)->bPlacedSplitter = true;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A tunnel named as its net at each label of each subnet of a net that
// has more than one, unless they're all members of one bus, which joins
// them (see IsJoinedByBus), or the subnet is one of a port's lines.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddTunnels(void)
{
	size				i;
	size				j;
	size				k;
	CKicadSchemNet*		pcNet;
	CKicadSchemSubnet*	pcSubnet;
	CKicadSchemLabel*	pcLabel;
	CTunnelView*		pcTunnel;
	size				uiItem;

	for (i = 0; i < mpcNetlist->NumNets(); i++)
	{
		pcNet = mpcNetlist->GetNet(i);
		if ((pcNet->NumSubnets() < 2) || IsJoinedByBus(pcNet))
		{
			continue;
		}
		for (j = 0; j < pcNet->NumSubnets(); j++)
		{
			pcSubnet = pcNet->GetSubnet(j);
			if (mapcPortLines.Find(pcSubnet) != ARRAY_ELEMENT_NOT_FOUND)
			{
				continue;
			}
			for (k = 0; k < pcSubnet->NumLabels(); k++)
			{
				pcLabel = pcSubnet->GetLabel(k);
				if (mpcNetlist->IsBusLabel(pcLabel))
				{
					continue;
				}
				pcTunnel = NewMalloc<CTunnelView>();
				pcTunnel->Init(0, 0, GetKicadSchemRotation(ROT_East, pcLabel->GetAngle()), mpcModel->GetNetName(pcNet), false, mpcFonts);
				uiItem = mpcModel->AddItem(pcTunnel, KSLIK_Tunnel, pcLabel->GetPosition(), pcTunnel->GetPortView((size)0), NULL);
				mpcModel->AddTerminal(pcSubnet, pcLabel->GetPosition(), pcTunnel->GetPortView((size)0), uiItem);
				mpsCounts->uiTunnels++;
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The bus the subnet is a member of (one of its taps' wires is the
// subnet), NULL if none.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBus* CKicadSchemLogicimBuses::GetMemberBus(CKicadSchemSubnet* pcSubnet)
{
	size				i;
	size				j;
	CKicadSchemBus*		pcBus;

	for (i = 0; i < mpcNetlist->NumBuses(); i++)
	{
		pcBus = mpcNetlist->GetBus(i);
		for (j = 0; j < pcBus->NumTaps(); j++)
		{
			if (pcBus->GetTap(j)->pcMember == pcSubnet)
			{
				return pcBus;
			}
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether every subnet of the net is a member of one bus (or of buses of
// the same name, which their tunnels join), so the splitters join them
// and its labels (in KiCad they name the bus's members) need no tunnels.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::IsJoinedByBus(CKicadSchemNet* pcNet)
{
	size				i;
	CKicadSchemBus*		pcFirst;
	CKicadSchemBus*		pcBus;

	pcFirst = NULL;
	for (i = 0; i < pcNet->NumSubnets(); i++)
	{
		pcBus = GetMemberBus(pcNet->GetSubnet(i));
		if (pcBus == NULL)
		{
			return false;
		}
		if (pcFirst == NULL)
		{
			pcFirst = pcBus;
		}
		else if ((pcBus != pcFirst) && ((pcBus->GetName() == NULL) || (pcFirst->GetName() == NULL) || (StringCompare(pcBus->GetName(), pcFirst->GetName()) != 0)))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The bus's tap the line is the wire of, NULL if it has none or more than
// one.
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemBusTap* CKicadSchemLogicimBuses::GetOnlyTap(CKicadSchemBus* pcBus, CKicadSchemSubnet* pcLine)
{
	size				i;
	SKicadSchemBusTap*	psTap;

	psTap = NULL;
	for (i = 0; i < pcBus->NumTaps(); i++)
	{
		if (pcBus->GetTap(i)->pcMember == pcLine)
		{
			if (psTap != NULL)
			{
				return NULL;
			}
			psTap = pcBus->GetTap(i);
		}
	}
	return psTap;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the lines, each a pin's wire with no other pin on it, are drawn
// onto one bus and are its members in its order, one after the other.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::FindDrawnBusLines(CArrayTemplatePtr<CKicadSchemSubnet>* papcLines, SKicadSchemLogicimBusPort* psPort)
{
	size				i;
	CKicadSchemSubnet*	pcLine;
	SKicadSchemBusTap*	psTap;
	size				uiMember;

	psPort->pcBus = GetMemberBus(papcLines->GetPtr(0));
	if (psPort->pcBus == NULL)
	{
		return false;
	}
	for (i = 0; i < papcLines->NumElements(); i++)
	{
		pcLine = papcLines->GetPtr(i);
		psTap = GetOnlyTap(psPort->pcBus, pcLine);
		uiMember = psPort->pcBus->GetMemberIndex(pcLine->GetNet()->GetName());
		if ((psTap == NULL) || (uiMember == ARRAY_ELEMENT_NOT_FOUND))
		{
			return false;
		}
		if (i == 0)
		{
			psPort->uiFirstMember = uiMember;
			psPort->sBusPoint = psTap->sBusPoint;
		}
		else if (uiMember != psPort->uiFirstMember + i)
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The name of the bus whose lines are named paszNames: the first's with
// "[0..7]" in place of the number that counts up along them ("DM0" to "DM7"
// are "DM[0..7]", "A8_{IN}" to "A15_{IN}" "A[8..15]_{IN}").  False if none of
// its numbers does.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemLinesBusName(CArrayChars* paszNames, CChars* pszName)
{
	const char*		szFirst;
	size			uiStart;
	size			uiEnd;
	size			i;
	int				iNumber;
	bool			bCounts;
	CChars			szLine;

	szFirst = paszNames->Get(0)->Text();
	for (uiStart = 0; szFirst[uiStart] != '\0'; uiStart = uiEnd)
	{
		uiEnd = uiStart + 1;
		if ((szFirst[uiStart] < '0') || (szFirst[uiStart] > '9'))
		{
			continue;
		}
		iNumber = 0;
		for (uiEnd = uiStart; (szFirst[uiEnd] >= '0') && (szFirst[uiEnd] <= '9') && (iNumber < KICAD_SCHEM_LOGICIM_MAX_LINE); uiEnd++)
		{
			iNumber = iNumber * 10 + (szFirst[uiEnd] - '0');
		}

		bCounts = true;
		for (i = 1; (i < paszNames->NumElements()) && bCounts; i++)
		{
			szLine.Init();
			szLine.Append(szFirst, (int)uiStart);
			szLine.Append(iNumber + (int)i);
			szLine.Append(&szFirst[uiEnd]);
			bCounts = szLine.Equals(paszNames->Get(i));
			szLine.Kill();
		}
		if (bCounts)
		{
			pszName->Append(szFirst, (int)uiStart);
			pszName->Append("[");
			pszName->Append(iNumber);
			pszName->Append("..");
			pszName->Append(iNumber + (int)paszNames->NumElements() - 1);
			pszName->Append("]");
			pszName->Append(&szFirst[uiEnd]);
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the lines, each a pin's wire, are a bus's in its order, one after
// the other: drawn onto it (see FindDrawnBusLines), or only labelled as its
// lines are (see GetKicadSchemLinesBusName) and going somewhere by those
// labels.  A line with another pin on it is drawn as a wire of its own, so
// its chip needs a pin for it.  psPort is then theirs, but for its port.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::FindBusLines(CArrayTemplatePtr<CKicadSchemSubnet>* papcLines, SKicadSchemLogicimBusPort* psPort)
{
	size				i;
	CKicadSchemSubnet*	pcLine;
	CArrayChars			aszNames;
	CChars				szName;
	bool				bLabelled;
	bool				bFound;

	memset(psPort, 0, sizeof(SKicadSchemLogicimBusPort));
	psPort->uiNumBits = papcLines->NumElements();
	bLabelled = true;
	for (i = 0; i < papcLines->NumElements(); i++)
	{
		pcLine = papcLines->GetPtr(i);
		if ((pcLine == NULL) || (pcLine->NumPins() != 1) || (pcLine->NumSheetPins() != 0) || (mapcPortLines.Find(pcLine) != ARRAY_ELEMENT_NOT_FOUND))
		{
			return false;
		}
		bLabelled &= (GetMemberBus(pcLine) == NULL) && (pcLine->GetNet()->NumSubnets() >= 2);
	}
	if (!bLabelled)
	{
		return FindDrawnBusLines(papcLines, psPort);
	}

	aszNames.Init();
	for (i = 0; i < papcLines->NumElements(); i++)
	{
		aszNames.Add(papcLines->GetPtr(i)->GetNet()->GetName());
	}
	szName.Init();
	bFound = GetKicadSchemLinesBusName(&aszNames, &szName);
	szName.Kill();
	aszNames.Kill();
	return bFound;
}


//////////////////////////////////////////////////////////////////////////
//
// The item's port (psPort's, see FindBusLines) in place of its lines, which
// aren't drawn: on the bus itself if it's as wide, otherwise on a subnet of
// its own, which AddBuses joins to its bus.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusPort(SKicadSchemLogicimBusPort* psPort, CArrayTemplatePtr<CKicadSchemSubnet>* papcLines, SFloat64Vec2* psPinPosition, size uiItem)
{
	size	i;

	psPort->uiFirstLine = mapcPortLines.NumElements();
	psPort->sPinPosition = *psPinPosition;
	for (i = 0; i < papcLines->NumElements(); i++)
	{
		mapcPortLines.Add(papcLines->GetPtr(i));
	}
	if ((psPort->pcBus != NULL) && (psPort->uiNumBits == psPort->pcBus->NumMembers()))
	{
		mpcModel->AddTerminal(psPort->pcBus->GetSubnet(), &psPort->sBusPoint, psPort->pcPortView, uiItem, true);
	}
	else
	{
		psPort->pcSubnet = MakeSubnet(papcLines->GetPtr(0)->GetNet());
		mpcModel->AddTerminal(psPort->pcSubnet, psPinPosition, psPort->pcPortView, uiItem, true);
	}
	masPorts.Add(psPort);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemSubnet* CKicadSchemLogicimBuses::MakeSubnet(CKicadSchemNet* pcNet)
{
	CKicadSchemSubnet*	pcSubnet;

	pcSubnet = NewMalloc<CKicadSchemSubnet>();
	pcSubnet->Init();
	pcSubnet->SetNet(pcNet);
	mapcMadeSubnets.Add(pcSubnet);
	return pcSubnet;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemNet* CKicadSchemLogicimBuses::GetPortNet(SKicadSchemLogicimBusPort* psPort, size uiBit)
{
	return GetPortLine(psPort, uiBit)->GetNet();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether two ports whose lines only labels make a bus are on the same nets,
// bit by bit.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::IsSamePortBus(SKicadSchemLogicimBusPort* psPort, SKicadSchemLogicimBusPort* psOther)
{
	size	i;

	if ((psPort->pcBus != NULL) || (psOther->pcBus != NULL) || (psPort->uiNumBits != psOther->uiNumBits))
	{
		return false;
	}
	for (i = 0; i < psPort->uiNumBits; i++)
	{
		if (mpcModel->GetGroup(GetPortNet(psPort, i)) != mpcModel->GetGroup(GetPortNet(psOther, i)))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the net (or one joined to it) goes anywhere but to bus ports.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::HasOtherLines(CKicadSchemNet* pcNet)
{
	size				i;
	size				j;
	CKicadSchemNet*		pcOther;
	CKicadSchemSubnet*	pcSubnet;

	for (i = 0; i < mpcNetlist->NumNets(); i++)
	{
		pcOther = mpcNetlist->GetNet(i);
		if (mpcModel->GetGroup(pcOther) != mpcModel->GetGroup(pcNet))
		{
			continue;
		}
		for (j = 0; j < pcOther->NumSubnets(); j++)
		{
			pcSubnet = pcOther->GetSubnet(j);
			if ((mapcPortLines.Find(pcSubnet) == ARRAY_ELEMENT_NOT_FOUND) && ((pcSubnet->NumPins() != 0) || (pcSubnet->NumSheetPins() != 0) || (GetMemberBus(pcSubnet) != NULL)))
			{
				return true;
			}
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The ports whose lines only labels make a bus, those on the same nets
// together (see AddLabelledPortGroup).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddLabelledPorts(void)
{
	CArraySize	auiPorts;
	CArraySize	auiDone;
	size		i;
	size		j;

	auiDone.Init();
	for (i = 0; i < masPorts.NumElements(); i++)
	{
		if ((masPorts.Get(i)->pcBus != NULL) || (auiDone.Find(i) != ARRAY_ELEMENT_NOT_FOUND))
		{
			continue;
		}
		auiPorts.Init();
		for (j = i; j < masPorts.NumElements(); j++)
		{
			if (IsSamePortBus(masPorts.Get(i), masPorts.Get(j)))
			{
				auiPorts.Add(j);
				auiDone.Add(j);
			}
		}
		AddLabelledPortGroup(&auiPorts);
		auiPorts.Kill();
	}
	auiDone.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The ports, all on the same nets, joined by a tunnel on each named as the
// bus their labels make, and if anything else is on a line, by a splitter
// from the bus to a tunnel for each such line.  A port on its own has the
// splitter beside it and needs no tunnel of its own.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddLabelledPortGroup(CArraySize* pauiPorts)
{
	SKicadSchemLogicimBusPort*			psPort;
	CArrayTemplatePtr<CKicadSchemNet>	apcNets;
	CArrayChars							aszNames;
	CChars								szName;
	CKicadSchemSubnet*					pcSubnet;
	size								i;
	bool								bOthers;

	psPort = masPorts.Get(pauiPorts->GetValue(0));
	apcNets.Init();
	aszNames.Init();
	bOthers = false;
	for (i = 0; i < psPort->uiNumBits; i++)
	{
		aszNames.Add(GetPortNet(psPort, i)->GetName());
		apcNets.Add(HasOtherLines(GetPortNet(psPort, i)) ? GetPortNet(psPort, i) : NULL);
		bOthers |= (apcNets.GetPtr(i) != NULL);
	}
	if (pauiPorts->NumElements() == 1)
	{
		if (bOthers)
		{
			AddLineSplitter(psPort, psPort->pcSubnet, &psPort->sPinPosition, psPort->uiNumBits, &apcNets, true);
		}
	}
	else
	{
		szName.Init();
		GetKicadSchemLinesBusName(&aszNames, &szName);
		for (i = 0; i < pauiPorts->NumElements(); i++)
		{
			AddAttachedTunnel(masPorts.Get(pauiPorts->GetValue(i))->pcSubnet, &masPorts.Get(pauiPorts->GetValue(i))->sPinPosition, szName.Text(), true);
		}
		if (bOthers)
		{
			pcSubnet = MakeSubnet(GetPortNet(psPort, 0));
			AddLineSplitter(psPort, pcSubnet, &psPort->sPinPosition, psPort->uiNumBits, &apcNets, false);
			AddAttachedTunnel(pcSubnet, &psPort->sPinPosition, szName.Text(), true);
		}
		szName.Kill();
	}
	aszNames.Kill();
	apcNets.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The tunnel at a place on the subnet where a component's port is, so it's
// attached to that port.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddAttachedTunnel(CKicadSchemSubnet* pcSubnet, SFloat64Vec2* psPosition, const char* szName, bool bBus)
{
	CTunnelView*	pcTunnel;
	size			uiItem;

	pcTunnel = NewMalloc<CTunnelView>();
	pcTunnel->Init(0, 0, ROT_East, szName, false, mpcFonts);
	uiItem = mpcModel->AddItem(pcTunnel, KSLIK_Tunnel, psPosition, pcTunnel->GetPortView((size)0), NULL);
	mpcModel->AddTerminal(pcSubnet, psPosition, pcTunnel->GetPortView((size)0), uiItem, bBus);
	mpsCounts->uiTunnels++;
}


//////////////////////////////////////////////////////////////////////////
//
// The lines of the ports drawn onto the bus that go elsewhere by their labels
// too: one splitter off the bus with a tunnel for each, as their own labels
// aren't drawn.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusLineTunnels(CKicadSchemBus* pcBus)
{
	CArrayTemplatePtr<CKicadSchemNet>	apcNets;
	SKicadSchemLogicimBusPort*			psPort;
	SKicadSchemLogicimBusPort*			psFirst;
	size								i;
	size								j;

	psFirst = NULL;
	apcNets.Init();
	for (i = 0; i < pcBus->NumMembers(); i++)
	{
		apcNets.Add(NULL);
	}
	for (i = 0; i < masPorts.NumElements(); i++)
	{
		psPort = masPorts.Get(i);
		for (j = 0; (j < psPort->uiNumBits) && (psPort->pcBus == pcBus); j++)
		{
			if (!IsJoinedByBus(GetPortNet(psPort, j)) && HasOtherLines(GetPortNet(psPort, j)))
			{
				apcNets.SetPtr(psPort->uiFirstMember + j, GetPortNet(psPort, j));
				psFirst = (psFirst == NULL) ? psPort : psFirst;
			}
		}
	}
	if (psFirst != NULL)
	{
		AddLineSplitter(psFirst, pcBus->GetSubnet(), &psFirst->sBusPoint, pcBus->NumMembers(), &apcNets, false);
	}
	apcNets.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A splitter from uiNumMembers lines, on pcSubnet at psStart, to an end with
// a tunnel for each that has a net in papcNets, and one end for the rest.
// Its ends face away from psPort's chip: it's wired straight to the port if
// bBesidePort, and otherwise further out from it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddLineSplitter(SKicadSchemLogicimBusPort* psPort, CKicadSchemSubnet* pcSubnet, SFloat64Vec2* psStart, size uiNumMembers, CArrayTemplatePtr<CKicadSchemNet>* papcNets, bool bBesidePort)
{
	CSplitterView*			pcSplitter;
	SSplitterParams			sParams;
	CArrayInt				aiFans;
	CArrayInt				aiSplitIndices;
	CArrayTemplatePtr<CKicadSchemNet>	apcEndNets;
	CKicadSchemSubnet*		pcEndSubnet;
	SFloat64Vec2			sPosition;
	ERotation				eRotation;
	size					uiFanOut;
	size					uiItem;
	size					i;
	int						iFacing;
	float64					fOut;

	apcEndNets.Init();
	for (i = 0; i < uiNumMembers; i++)
	{
		if (papcNets->GetPtr(i) != NULL)
		{
			apcEndNets.Add(papcNets->GetPtr(i));
		}
	}
	uiFanOut = apcEndNets.NumElements() + ((apcEndNets.NumElements() < uiNumMembers) ? 1 : 0);
	iFacing = CTraceAutoConnector::GetPortFacing(psPort->pcPortView);
	aiFans.Init();
	eRotation = OrderKicadSchemSplitterEnds((int32)uiNumMembers, (int32)uiFanOut, KICAD_SCHEM_LOGICIM_SPLITTER_SPACING, iFacing, IsDirectionHorizontal(iFacing), &aiFans);

	uiFanOut = 0;
	aiSplitIndices.Init();
	for (i = 0; i < uiNumMembers; i++)
	{
		aiSplitIndices.Add((papcNets->GetPtr(i) != NULL) ? aiFans.GetValue(uiFanOut++) : aiFans.GetValue(apcEndNets.NumElements()));
	}
	pcSplitter = NewMalloc<CSplitterView>();
	sParams.Init((int32)uiNumMembers, (int32)aiFans.NumElements());
	sParams.iGridSpacing = KICAD_SCHEM_LOGICIM_SPLITTER_SPACING;

	//Its start level with its middle end, as the port is with the middle of the pins it's in place of (see
	//CKicadSchemLogicimConverter::AddLogic74BusPort): the ends keep clear of the ways out of the chip's other pins.
	sParams.iEndOffset = (int32)(aiFans.NumElements() - 1) / 2 * KICAD_SCHEM_LOGICIM_SPLITTER_SPACING;
	pcSplitter->Init(0, 0, eRotation, "", &sParams, aiSplitIndices.GetData());
	aiSplitIndices.Kill();

	fOut = bBesidePort ? 0 : KICAD_SCHEM_LOGICIM_PORT_SPLITTER_DISTANCE * KICAD_SCHEM_LOGICIM_GRID / KICAD_SCHEM_LOGICIM_SCALE;
	sPosition.Init(psPort->sPinPosition.x + gaiDirectionX[iFacing] * fOut, psPort->sPinPosition.y + gaiDirectionY[iFacing] * fOut);
	uiItem = mpcModel->AddItem(pcSplitter, KSLIK_Splitter, &sPosition, NULL, NULL);
	mpcModel->AddTerminal(pcSubnet, psStart, pcSplitter->GetStartPortView(), uiItem, true);
	for (i = 0; i < apcEndNets.NumElements(); i++)
	{
		pcEndSubnet = MakeSubnet(apcEndNets.GetPtr(i));
		mpcModel->AddTerminal(pcEndSubnet, &sPosition, pcSplitter->GetEndPortView(aiFans.GetValue(i)), uiItem);
		AddAttachedTunnel(pcEndSubnet, &sPosition, mpcModel->GetNetName(apcEndNets.GetPtr(i)), false);
	}
	if (bBesidePort)
	{
		AddPortSplitterPair(psPort, pcSplitter, pcSplitter->GetStartPortView(), uiItem);
	}
	aiFans.Kill();
	apcEndNets.Kill();
	mpsCounts->uiSplitters++;
}


//////////////////////////////////////////////////////////////////////////
//
// The splitter kept beside the port, its pcEnd wired straight to it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddPortSplitterPair(SKicadSchemLogicimBusPort* psPort, CSplitterView* pcSplitter, CPortView* pcEnd, size uiItem)
{
	SKicadSchemLogicimSplitter*		psSplitter;
	SKicadSchemLogicimSplitterPair*	psPair;

	mpcModel->GetItem(uiItem)->bPlacedSplitter = true;
	psPair = masSplitterPairs.Add();
	psPair->pcPin = psPort->pcPortView;
	psPair->pcEnd = pcEnd;
	psSplitter = masSplitters.Add();
	psSplitter->pcSplitter = pcSplitter;
	psSplitter->iFacing = CTraceAutoConnector::GetPortFacing(psPort->pcPortView);
	psSplitter->iGap = KICAD_SCHEM_LOGICIM_SPLITTER_GAP;
	psSplitter->uiFirstPair = masSplitterPairs.NumElements() - 1;
	psSplitter->uiNumPairs = 1;
}


//////////////////////////////////////////////////////////////////////////
//
// A splitter beside the port's chip taking its members out of a wider bus,
// one end as wide as the port and the other the rest of the bus.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimBuses::AddBusPortSplitter(SKicadSchemLogicimBusPort* psPort)
{
	CSplitterView*	pcSplitter;
	SSplitterParams	sParams;
	CArrayInt		aiFans;
	CArrayInt		aiSplitIndices;
	ERotation		eRotation;
	size			uiBitWidth;
	size			uiItem;
	size			i;
	int				iFacing;
	bool			bPort;

	uiBitWidth = psPort->pcBus->NumMembers();
	if (psPort->uiNumBits == uiBitWidth)
	{
		return;
	}

	iFacing = CTraceAutoConnector::GetPortFacing(psPort->pcPortView);
	aiFans.Init();
	eRotation = OrderKicadSchemSplitterEnds((int32)uiBitWidth, 2, KICAD_SCHEM_LOGICIM_SPLITTER_SPACING, OppositeDirection(iFacing), IsDirectionHorizontal(iFacing), &aiFans);
	aiSplitIndices.Init();
	for (i = 0; i < uiBitWidth; i++)
	{
		bPort = (i >= psPort->uiFirstMember) && (i < psPort->uiFirstMember + psPort->uiNumBits);
		aiSplitIndices.Add(aiFans.GetValue(bPort ? 0 : 1));
	}
	pcSplitter = NewMalloc<CSplitterView>();
	sParams.Init((int32)uiBitWidth, 2);
	sParams.iGridSpacing = KICAD_SCHEM_LOGICIM_SPLITTER_SPACING;
	sParams.iEndOffset = 0;
	pcSplitter->Init(0, 0, eRotation, "", &sParams, aiSplitIndices.GetData());
	aiSplitIndices.Kill();

	uiItem = mpcModel->AddItem(pcSplitter, KSLIK_Splitter, &psPort->sBusPoint, NULL, NULL);
	mpcModel->AddTerminal(psPort->pcBus->GetSubnet(), &psPort->sBusPoint, pcSplitter->GetStartPortView(), uiItem, true);
	mpcModel->AddTerminal(psPort->pcSubnet, &psPort->sPinPosition, pcSplitter->GetEndPortView(aiFans.GetValue(0)), uiItem, true);
	AddPortSplitterPair(psPort, pcSplitter, pcSplitter->GetEndPortView(aiFans.GetValue(0)), uiItem);
	aiFans.Kill();
	mpsCounts->uiSplitters++;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the port is a component's pin a splitter beside it is wired
// straight to.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimBuses::IsSplitterPin(CPortView* pcPortView)
{
	size	i;

	for (i = 0; i < masSplitterPairs.NumElements(); i++)
	{
		if (masSplitterPairs.Get(i)->pcPin == pcPortView)
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemLogicimBuses::NumMadeSubnets(void) const { return mapcMadeSubnets.NumElements(); }
CKicadSchemSubnet* CKicadSchemLogicimBuses::GetMadeSubnet(size uiIndex) { return mapcMadeSubnets.SafeGetPtr(uiIndex); }
size CKicadSchemLogicimBuses::NumPorts(void) const { return masPorts.NumElements(); }
SKicadSchemLogicimBusPort* CKicadSchemLogicimBuses::GetPort(size uiIndex) { return masPorts.SafeGet(uiIndex); }
CKicadSchemSubnet* CKicadSchemLogicimBuses::GetPortLine(SKicadSchemLogicimBusPort* psPort, size uiBit) { return mapcPortLines.GetPtr(psPort->uiFirstLine + uiBit); }
size CKicadSchemLogicimBuses::NumSplitters(void) const { return masSplitters.NumElements(); }
SKicadSchemLogicimSplitter* CKicadSchemLogicimBuses::GetSplitter(size uiIndex) { return masSplitters.SafeGet(uiIndex); }
size CKicadSchemLogicimBuses::NumSplitterPairs(void) const { return masSplitterPairs.NumElements(); }
SKicadSchemLogicimSplitterPair* CKicadSchemLogicimBuses::GetSplitterPair(size uiIndex) { return masSplitterPairs.SafeGet(uiIndex); }

