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
#include <stdlib.h>
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/Logger.h"
#include "BaseLib/LogString.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/Circuit.h"
#include "MicroprocessorLib/Port.h"
#include "CircuitView.h"
#include "CircuitWiring.h"
#include "BoardConnectors.h"
#include "PlugView.h"
#include "ValueView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::Init(CCircuitSimulation* pcSimulation)
{
	mpcSimulation = pcSimulation;
	masLevels.Init();
	muiNumNodes = 0;
	mcParents.Init();
	masNodeNets.Init();
	muiNumNets = 0;
	masNets.Init();
	mcBitParents.Init();
	mpapcDetachedComponents = NULL;
	mpapcDetachedTraces = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The traces belong to the simulation's circuit.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::Kill(void)
{
	size	i;

	for (i = 0; i < masNets.NumElements(); i++)
	{
		masNets.Get(i)->apcTraces.Kill();
	}
	masNets.Kill();
	mcBitParents.Kill();
	masNodeNets.Kill();
	mcParents.Kill();
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		masLevels.Get(i)->apcPortViews.Kill();
	}
	masLevels.Kill();
	mpcSimulation = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The views (either can be NULL) that join nothing when wired.  The
// arrays must last until the wiring is done.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::SetDetached(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces)
{
	mpapcDetachedComponents = papcComponents;
	mpapcDetachedTraces = papcTraces;
}


//////////////////////////////////////////////////////////////////////////
//
// Wires the circuit of the path and the subcircuits in it.  The traces are
// given to the wires and the simulation is started (if bStart) before the
// ports are wired, as Logicim's editor wires them, so each port sees its
// trace go from undriven to whatever drives it.  Gates only act on
// transitions; wired before the start, a supply driving a gate's input
// wouldn't be seen.  A simulation that's going to be loaded is wired
// without events; its state comes from the file.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::Wire(CViewPath* pcViewPath, bool bStart)
{
	size	i;
	bool	bResult;

	bResult = MakeTraces(pcViewPath, false);
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		SetLevelTraces(masLevels.Get(i));
	}
	if (bStart)
	{
		mpcSimulation->SimulationStarted();
	}
	bResult &= ConnectLevels(bStart);
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Wires the running simulation of the path again after its circuits have
// been edited, as Logicim's editor makes new traces for the connections
// an edit touched.  The nets are found afresh, but each set of joined
// bits keeps the trace most of its ports (and wires) are already on, so
// ports whose nets didn't change aren't disturbed.  Every port on the
// wrong trace is disconnected first, then they're all connected live to
// their new traces.  Components added to the circuits must already be
// made and started, and those taken out destroyed.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::Rewire(CViewPath* pcViewPath)
{
	size	i;
	bool	bResult;

	bResult = MakeTraces(pcViewPath, true);
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		DisconnectLevel(masLevels.Get(i));
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		SetLevelTraces(masLevels.Get(i));
	}
	bResult &= ConnectLevels(true);
	RemoveUnusedTraces();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Joins the path's nodes into nets and makes the traces for their bits,
// reusing the traces the bits are already on if bReuse.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::MakeTraces(CViewPath* pcViewPath, bool bReuse)
{
	bool					bResult;
	CArrayTraceViewTracePtr	apcBitTraces;

	bResult = JoinNodes(pcViewPath);
	FindBits();
	apcBitTraces.Init();
	if (bReuse)
	{
		ReuseBitTraces(&apcBitTraces);
	}
	AddBitTraces(&apcBitTraces);
	CreateNetTraces(&apcBitTraces);
	apcBitTraces.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Connects every level's ports to their traces, then finds the junctions.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::ConnectLevels(bool bStart)
{
	size	i;
	bool	bResult;

	bResult = true;
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		bResult &= ConnectLevel(masLevels.Get(i), bStart);
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		masLevels.Get(i)->pcCircuit->CalculateJunctions();
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the levels and joins their nodes into nets.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::JoinNodes(CViewPath* pcViewPath)
{
	size			i;
	size			uiNode;
	bool			bResult;
	SWiringLevel*	psLevel;

	bResult = AddLevels(pcViewPath, -1, NULL);

	uiNode = 0;
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		psLevel->uiFirstNode = uiNode;
		uiNode += NumLevelTraces(psLevel) + psLevel->apcPortViews.NumElements();
	}
	muiNumNodes = uiNode;
	for (i = 0; i < muiNumNodes; i++)
	{
		mcParents.Add();
	}

	for (i = 0; i < masLevels.NumElements(); i++)
	{
		JoinLevel(masLevels.Get(i));
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		JoinPins(masLevels.Get(i));
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		JoinPlugs(i);
	}
	bResult &= FindNets();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// A level for the path and then, depth first, for each subcircuit
// instance in its circuit.  Levels are added as they're found, so a
// pointer to one is only good until the next is added.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::AddLevels(CViewPath* pcViewPath, int iParent, CCircuitInstanceView* pcInstanceView)
{
	SWiringLevel*			psLevel;
	CCircuitView*			pcCircuit;
	size					i;
	int						iLevel;
	CCircuitInstanceView*	pcChildInstance;
	CViewPath*				pcChild;
	bool					bResult;

	pcCircuit = pcViewPath->GetCircuitView();
	iLevel = (int)masLevels.NumElements();
	psLevel = masLevels.Add();
	psLevel->pcViewPath = pcViewPath;
	psLevel->pcCircuit = pcCircuit;
	psLevel->apcPortViews.Init();
	psLevel->uiFirstNode = 0;
	psLevel->iParent = iParent;
	psLevel->pcInstanceView = pcInstanceView;
	pcCircuit->CollectPortViews(&psLevel->apcPortViews);
	pcCircuit->CollectHiddenPortViews(&psLevel->apcPortViews);

	bResult = true;
	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcChildInstance = pcCircuit->GetComponent(i)->GetCircuitInstanceView();
		if (pcChildInstance != NULL)
		{
			pcChild = pcViewPath->GetChild(pcChildInstance);
			if ((pcChild == NULL) || !pcChild->ContainsCircuitSimulation(mpcSimulation))
			{
				bResult = false;
			}
			else
			{
				bResult &= AddLevels(pcChild, iLevel, pcChildInstance);
			}
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// In a circuit, wires that touch, port views on a wire, port views on the
// same grid point and the port views of views with the same connection
// name are joined.  Detached views join nothing.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::JoinLevel(SWiringLevel* psLevel)
{
	CCircuitView*		pcCircuit;
	CArrayPortViewPtr*	papcPortViews;
	size				uiTraces;
	size				i;
	size				j;
	int					iFirst;
	CPortView*			pcPortView;
	CPortView*			pcOtherPortView;
	const char*			szName;
	const char*			szOtherName;

	pcCircuit = psLevel->pcCircuit;
	papcPortViews = &psLevel->apcPortViews;
	uiTraces = NumLevelTraces(psLevel);
	iFirst = (int)psLevel->uiFirstNode;
	for (i = 0; i < uiTraces; i++)
	{
		if (IsDetached(pcCircuit->GetTrace(i)))
		{
			continue;
		}
		for (j = i + 1; j < uiTraces; j++)
		{
			if (!IsDetached(pcCircuit->GetTrace(j)) && pcCircuit->GetTrace(i)->Touches(pcCircuit->GetTrace(j)))
			{
				mcParents.JoinToFirst((size)iFirst + i, (size)iFirst + j);
			}
		}
	}
	for (i = 0; i < papcPortViews->NumElements(); i++)
	{
		pcPortView = papcPortViews->GetPtr(i);
		if (IsDetached(pcPortView))
		{
			continue;
		}
		for (j = 0; (j < uiTraces) && !pcPortView->IsHidden(); j++)
		{
			if (!IsDetached(pcCircuit->GetTrace(j)) && pcCircuit->GetTrace(j)->Contains(pcPortView->GetGridPosition()))
			{
				mcParents.JoinToFirst((size)iFirst + uiTraces + i, (size)iFirst + j);
			}
		}
		szName = pcPortView->GetConnectionName();
		for (j = i + 1; j < papcPortViews->NumElements(); j++)
		{
			pcOtherPortView = papcPortViews->GetPtr(j);
			if (IsDetached(pcOtherPortView))
			{
				continue;
			}
			if (!pcPortView->IsHidden() && !pcOtherPortView->IsHidden() && (pcOtherPortView->GetGridPosition() == pcPortView->GetGridPosition()))
			{
				mcParents.JoinToFirst((size)iFirst + uiTraces + i, (size)iFirst + uiTraces + j);
			}
			else if (szName != NULL)
			{
				szOtherName = pcOtherPortView->GetConnectionName();
				if ((szOtherName != NULL) && (StringCompare(szName, szOtherName) == 0))
				{
					mcParents.JoinToFirst((size)iFirst + uiTraces + i, (size)iFirst + uiTraces + j);
				}
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Joins the port view of each of an instance's pins, in its parent's
// circuit, to the port view of the pin in the subcircuit.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::JoinPins(SWiringLevel* psLevel)
{
	SWiringLevel*		psParent;
	CArrayPinPortJoin	asJoins;
	size				i;
	SPinPortJoin*		psJoin;
	int					iOutside;
	int					iInside;

	if (psLevel->iParent < 0)
	{
		return;
	}

	psParent = masLevels.Get(psLevel->iParent);
	asJoins.Init();
	psLevel->pcInstanceView->GetPinPortJoins(&asJoins);
	for (i = 0; i < asJoins.NumElements(); i++)
	{
		psJoin = asJoins.Get(i);
		iOutside = GetPortViewNode(psParent, psJoin->pcOutside);
		iInside = GetPortViewNode(psLevel, psJoin->pcInside);
		if ((iOutside != -1) && (iInside != -1))
		{
			mcParents.JoinToFirst((size)iOutside, (size)iInside);
		}
	}
	asJoins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// For each plug in the level's circuit, joins the pins of the same numbers of
// the two connectors it plugs together.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::JoinPlugs(size uiLevel)
{
	CCircuitView*	pcCircuit;
	CPlugView*		pcPlug;
	CArrayChars		aaszNumbers[NUM_PLUG_ENDS];
	CArrayInt		aaiNodes[NUM_PLUG_ENDS];
	size			i;
	size			j;
	size			uiOther;

	pcCircuit = masLevels.Get(uiLevel)->pcCircuit;
	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcPlug = pcCircuit->GetComponent(i)->GetPlugView();
		if (pcPlug == NULL)
		{
			continue;
		}
		for (j = 0; j < NUM_PLUG_ENDS; j++)
		{
			aaszNumbers[j].Init();
			aaiNodes[j].Init();
			GetPlugEndNodes(uiLevel, pcPlug, j, &aaszNumbers[j], &aaiNodes[j]);
		}
		for (j = 0; j < aaszNumbers[0].NumElements(); j++)
		{
			uiOther = aaszNumbers[1].GetIndex(aaszNumbers[0].GetText(j));
			if (uiOther != ARRAY_ELEMENT_NOT_FOUND)
			{
				mcParents.JoinToFirst((size)aaiNodes[0].GetValue(j), (size)aaiNodes[1].GetValue(uiOther));
			}
		}
		for (j = 0; j < NUM_PLUG_ENDS; j++)
		{
			aaszNumbers[j].Kill();
			aaiNodes[j].Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The numbers of the pins of the connector at the end of a plug in the level,
// and the node of each: the port view of the board's own pin, or of the
// socket's.  Those joined to nothing in the board are left out.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::GetPlugEndNodes(size uiLevel, CPlugView* pcPlug, size uiEnd, CArrayChars* paszNumbers, CArrayInt* paiNodes)
{
	size				uiBoard;
	size				uiPinLevel;
	CArrayConnectorPin	asPins;
	SConnectorPin*		psPin;
	size				i;
	int					iNode;

	uiBoard = FindChildLevel(uiLevel, pcPlug->FindBoard(masLevels.Get(uiLevel)->pcCircuit, uiEnd));
	if (uiBoard == ARRAY_ELEMENT_NOT_FOUND)
	{
		return;
	}
	asPins.Init();
	GetConnectorPins(masLevels.Get(uiBoard)->pcCircuit, pcPlug->GetEnd(uiEnd)->szConnector.Text(), &asPins);
	for (i = 0; i < asPins.NumElements(); i++)
	{
		psPin = asPins.Get(i);
		uiPinLevel = (psPin->pcSocket != NULL) ? FindChildLevel(uiBoard, psPin->pcSocket) : uiBoard;
		if ((psPin->pcPin != NULL) && (uiPinLevel != ARRAY_ELEMENT_NOT_FOUND))
		{
			iNode = GetPortViewNode(masLevels.Get(uiPinLevel), psPin->pcPin->GetPortView((size)0));
			if (iNode != -1)
			{
				paszNumbers->Add(psPin->szNumber.Text());
				paiNodes->Add(iNode);
			}
		}
	}
	KillRecords(&asPins);
}


//////////////////////////////////////////////////////////////////////////
//
// The level of the instance in the level's circuit.
//
//////////////////////////////////////////////////////////////////////////
size CCircuitWiring::FindChildLevel(size uiLevel, CCircuitInstanceView* pcInstanceView)
{
	size	i;

	for (i = uiLevel + 1; (pcInstanceView != NULL) && (i < masLevels.NumElements()); i++)
	{
		if ((masLevels.Get(i)->iParent == (int)uiLevel) && (masLevels.Get(i)->pcInstanceView == pcInstanceView))
		{
			return i;
		}
	}
	return ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
// A net is as wide as its widest port view; one with no ports gets a
// single trace to show it's undriven.  Roots that are nets (anything with
// a wire that isn't detached, and port views joined to another) are
// numbered in masNodeNets
// (-1 for the others) with their widths, by root.
// Fails if ports of different widths are joined.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::FindNets(void)
{
	size			i;
	size			j;
	int				iRoot;
	int				iWidth;
	SWiringLevel*	psLevel;
	CPortView*		pcPortView;
	bool			bResult;
	size			uiTraces;
	SWiringNodeNet*	psNodeNet;

	bResult = true;
	for (i = 0; i < muiNumNodes; i++)
	{
		psNodeNet = masNodeNets.Add();
		psNodeNet->iNet = -1;
		psNodeNet->iWidth = 0;
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		uiTraces = NumLevelTraces(psLevel);
		for (j = 0; j < psLevel->apcPortViews.NumElements(); j++)
		{
			pcPortView = psLevel->apcPortViews.GetPtr(j);
			iRoot = (int)mcParents.Find(psLevel->uiFirstNode + uiTraces + j);
			iWidth = (int)pcPortView->NumPorts(psLevel->pcViewPath, mpcSimulation);
			psNodeNet = masNodeNets.Get(iRoot);
			if ((psNodeNet->iWidth != 0) && (iWidth != 0) && (psNodeNet->iWidth != iWidth))
			{
				gcLogger.Error2(__METHOD__, " Ports of different widths are connected at [", IntToString(pcPortView->GetGridPosition().x), ", ", IntToString(pcPortView->GetGridPosition().y), "].", NULL);
				bResult = false;
			}
			if (iWidth > psNodeNet->iWidth)
			{
				psNodeNet->iWidth = iWidth;
			}
		}
	}

	muiNumNets = 0;
	for (i = 0; i < muiNumNodes; i++)
	{
		iRoot = (int)mcParents.Find(i);
		if ((IsTraceNode(i) && !IsDetachedTraceNode(i)) || (iRoot != (int)i))
		{
			psNodeNet = masNodeNets.Get(iRoot);
			if (psNodeNet->iNet == -1)
			{
				psNodeNet->iNet = (int)muiNumNets;
				muiNumNets++;
			}
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Numbers the bits of the nets, from each net's iFirstBit, and
// joins those the components join (GetBitJoins) in mcBitParents; each
// set of joined bits gets one trace.  A join to a port view that isn't on
// a net joins nothing.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::FindBits(void)
{
	size					i;
	size					j;
	int						iRoot;
	int						iNet;
	int						iBits;
	int						iWidth;
	CArrayPortBitJoin		asJoins;
	SPortBitJoin*			psJoin;
	int						iFromNet;
	int						iToNet;
	int						iBit;
	SWiringLevel*			psLevel;
	SWiringNet*				psNet;

	for (i = 0; i < muiNumNets; i++)
	{
		psNet = masNets.Add();
		psNet->iFirstBit = 0;
		psNet->iBitWidth = 0;
		psNet->apcTraces.Init();
	}
	for (i = 0; i < muiNumNodes; i++)
	{
		iRoot = (int)mcParents.Find(i);
		if ((int)i == iRoot)
		{
			iNet = masNodeNets.Get(iRoot)->iNet;
			if (iNet != -1)
			{
				iWidth = masNodeNets.Get(iRoot)->iWidth;
				masNets.Get(iNet)->iBitWidth = (iWidth == 0) ? 1 : iWidth;
			}
		}
	}
	iBits = 0;
	for (i = 0; i < muiNumNets; i++)
	{
		psNet = masNets.Get(i);
		psNet->iFirstBit = iBits;
		iBits += psNet->iBitWidth;
	}

	for (iBit = 0; iBit < iBits; iBit++)
	{
		mcBitParents.Add();
	}
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		asJoins.Init();
		for (j = 0; j < psLevel->pcCircuit->NumComponents(); j++)
		{
			psLevel->pcCircuit->GetComponent(j)->GetBitJoins(&asJoins);
		}
		for (j = 0; j < asJoins.NumElements(); j++)
		{
			psJoin = asJoins.Get(j);
			iFromNet = GetPortViewNet(psLevel, psJoin->pcFrom);
			iToNet = GetPortViewNet(psLevel, psJoin->pcTo);
			if ((iFromNet != -1) && (iToNet != -1) &&
				(psJoin->uiFromBit < (size)masNets.Get(iFromNet)->iBitWidth) && (psJoin->uiToBit < (size)masNets.Get(iToNet)->iBitWidth))
			{
				mcBitParents.JoinToFirst((size)masNets.Get(iFromNet)->iFirstBit + psJoin->uiFromBit, (size)masNets.Get(iToNet)->iFirstBit + psJoin->uiToBit);
			}
		}
		asJoins.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A trace the ports (or wires) of a set of joined bits are on, and how
// many of them.
//
//////////////////////////////////////////////////////////////////////////
struct SBitTraceVote
{
	int		iRoot;
	CTrace*	pcTrace;
	int		iVotes;
};


typedef CArrayTemplate<SBitTraceVote>	CArrayBitTraceVote;


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AddBitTraceVote(CArrayBitTraceVote* pasVotes, int iRoot, CTrace* pcTrace)
{
	size			i;
	SBitTraceVote*	psVote;

	if (pcTrace == NULL)
	{
		return;
	}
	for (i = 0; i < pasVotes->NumElements(); i++)
	{
		psVote = pasVotes->Get(i);
		if ((psVote->iRoot == iRoot) && (psVote->pcTrace == pcTrace))
		{
			psVote->iVotes++;
			return;
		}
	}
	psVote = pasVotes->Add();
	psVote->iRoot = iRoot;
	psVote->pcTrace = pcTrace;
	psVote->iVotes = 1;
}


//////////////////////////////////////////////////////////////////////////
//
// Most votes first.
//
//////////////////////////////////////////////////////////////////////////
static int CompareBitTraceVotes(const void* pv1, const void* pv2)
{
	return ((SBitTraceVote*)pv2)->iVotes - ((SBitTraceVote*)pv1)->iVotes;
}


//////////////////////////////////////////////////////////////////////////
//
// Gives each set of joined bits (by root) the trace most of its ports and
// wires are already on, if another set hasn't got it.  Sets on no trace
// are left NULL.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::ReuseBitTraces(CArrayTraceViewTracePtr* papcBitTraces)
{
	size						i;
	size						j;
	size						k;
	SWiringLevel*				psLevel;
	size						uiTraces;
	int							iNet;
	CPortView*					pcPortView;
	CArrayTraceViewTracePtr*	papcOldTraces;
	CArrayBitTraceVote			asVotes;
	SBitTraceVote*				psVote;

	asVotes.Init();
	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		uiTraces = NumLevelTraces(psLevel);
		for (j = 0; j < psLevel->apcPortViews.NumElements(); j++)
		{
			iNet = GetNodeNet(psLevel->uiFirstNode + uiTraces + j);
			if (iNet != -1)
			{
				pcPortView = psLevel->apcPortViews.GetPtr(j);
				for (k = 0; (k < pcPortView->NumPorts(psLevel->pcViewPath, mpcSimulation)) && (k < (size)masNets.Get(iNet)->iBitWidth); k++)
				{
					AddBitTraceVote(&asVotes, GetBitRoot(iNet, k), pcPortView->GetPort(psLevel->pcViewPath, mpcSimulation, k)->GetTrace());
				}
			}
		}
		for (j = 0; j < uiTraces; j++)
		{
			iNet = GetNodeNet(psLevel->uiFirstNode + j);
			papcOldTraces = psLevel->pcCircuit->GetTrace(j)->GetTraces(psLevel->pcViewPath, mpcSimulation);
			if ((iNet != -1) && (papcOldTraces != NULL))
			{
				for (k = 0; (k < papcOldTraces->NumElements()) && (k < (size)masNets.Get(iNet)->iBitWidth); k++)
				{
					AddBitTraceVote(&asVotes, GetBitRoot(iNet, k), papcOldTraces->GetPtr(k));
				}
			}
		}
	}

	for (i = 0; i < mcBitParents.NumElements(); i++)
	{
		papcBitTraces->Add(NULL);
	}
	asVotes.TimSort(CompareBitTraceVotes);
	for (i = 0; i < asVotes.NumElements(); i++)
	{
		psVote = asVotes.Get(i);
		if ((papcBitTraces->GetPtr(psVote->iRoot) == NULL) && (papcBitTraces->Find(psVote->pcTrace) == ARRAY_ELEMENT_NOT_FOUND))
		{
			papcBitTraces->SetPtr(psVote->iRoot, psVote->pcTrace);
		}
	}
	asVotes.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A new trace for each set of joined bits (by root) that hasn't got one.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::AddBitTraces(CArrayTraceViewTracePtr* papcBitTraces)
{
	size		i;
	size		k;
	int			iRoot;
	CCircuit*	pcCircuit;

	while (papcBitTraces->NumElements() < mcBitParents.NumElements())
	{
		papcBitTraces->Add(NULL);
	}
	pcCircuit = mpcSimulation->GetCircuit();
	for (i = 0; i < muiNumNets; i++)
	{
		for (k = 0; k < (size)masNets.Get(i)->iBitWidth; k++)
		{
			iRoot = GetBitRoot((int)i, k);
			if (papcBitTraces->GetPtr(iRoot) == NULL)
			{
				papcBitTraces->SetPtr(iRoot, pcCircuit->AddTrace());
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The traces of each net by bit, into its apcTraces, from those of the
// sets of joined bits.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::CreateNetTraces(CArrayTraceViewTracePtr* papcBitTraces)
{
	size	i;
	size	k;

	for (i = 0; i < muiNumNets; i++)
	{
		for (k = 0; k < (size)masNets.Get(i)->iBitWidth; k++)
		{
			masNets.Get(i)->apcTraces.Add(papcBitTraces->GetPtr(GetBitRoot((int)i, k)));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Every wire is on a net, except a detached one, which loses its traces.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::SetLevelTraces(SWiringLevel* psLevel)
{
	size	i;
	int		iNet;

	for (i = 0; i < NumLevelTraces(psLevel); i++)
	{
		iNet = GetNodeNet(psLevel->uiFirstNode + i);
		if (iNet == -1)
		{
			psLevel->pcCircuit->GetTrace(i)->ClearTraces(psLevel->pcViewPath, mpcSimulation);
		}
		else
		{
			psLevel->pcCircuit->GetTrace(i)->SetTraces(psLevel->pcViewPath, mpcSimulation, &masNets.Get(iNet)->apcTraces);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Disconnects, live, each port of the level that's on a trace other than
// its net's (or on any trace when it's on no net).
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::DisconnectLevel(SWiringLevel* psLevel)
{
	size			i;
	size			k;
	int				iNet;
	size			uiTraces;
	CPortView*		pcPortView;
	CPort*			pcPort;
	CTimeline*		pcTimeline;
	CViewPath*		pcViewPath;

	pcTimeline = mpcSimulation->GetTimeline();
	pcViewPath = psLevel->pcViewPath;
	uiTraces = NumLevelTraces(psLevel);
	for (i = 0; i < psLevel->apcPortViews.NumElements(); i++)
	{
		pcPortView = psLevel->apcPortViews.GetPtr(i);
		iNet = GetNodeNet(psLevel->uiFirstNode + uiTraces + i);
		for (k = 0; k < pcPortView->NumPorts(pcViewPath, mpcSimulation); k++)
		{
			pcPort = pcPortView->GetPort(pcViewPath, mpcSimulation, k);
			if ((pcPort->GetTrace() != NULL) && ((iNet == -1) || (pcPort->GetTrace() != masNets.Get(iNet)->apcTraces.GetPtr(k))))
			{
				pcPort->Disconnect(pcTimeline);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Connects the ports of each port view on a net to its traces, live if
// the simulation was started.  Ports already on their traces are left.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::ConnectLevel(SWiringLevel* psLevel, bool bStart)
{
	size			i;
	size			k;
	int				iNet;
	size			uiTraces;
	CPortView*		pcPortView;
	CPort*			pcPort;
	CTrace*			pcTrace;
	CTimeline*		pcTimeline;
	CViewPath*		pcViewPath;
	bool			bResult;

	pcTimeline = mpcSimulation->GetTimeline();
	pcViewPath = psLevel->pcViewPath;
	uiTraces = NumLevelTraces(psLevel);
	bResult = true;
	for (i = 0; i < psLevel->apcPortViews.NumElements(); i++)
	{
		pcPortView = psLevel->apcPortViews.GetPtr(i);
		iNet = GetNodeNet(psLevel->uiFirstNode + uiTraces + i);
		if (iNet != -1)
		{
			for (k = 0; k < pcPortView->NumPorts(pcViewPath, mpcSimulation); k++)
			{
				pcPort = pcPortView->GetPort(pcViewPath, mpcSimulation, k);
				pcTrace = masNets.Get(iNet)->apcTraces.GetPtr(k);
				if (pcPort->GetTrace() == pcTrace)
				{
					continue;
				}
				if (bStart)
				{
					bResult &= pcPort->ConnectLive(pcTrace, pcTimeline);
				}
				else
				{
					bResult &= pcPort->Connect(pcTrace);
				}
			}
		}
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Removes the traces of the simulation's circuit left with no ports and
// on no net.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitWiring::RemoveUnusedTraces(void)
{
	CCircuit*	pcCircuit;
	CTrace*		pcTrace;
	size		i;

	pcCircuit = mpcSimulation->GetCircuit();
	for (i = pcCircuit->NumTraces(); i > 0; i--)
	{
		pcTrace = pcCircuit->GetTrace(i - 1);
		if ((pcTrace->NumConnectedPorts() == 0) && !IsNetTrace(pcTrace))
		{
			pcCircuit->RemoveTrace(pcTrace);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::IsNetTrace(CTrace* pcTrace)
{
	size	i;

	for (i = 0; i < muiNumNets; i++)
	{
		if (masNets.Get(i)->apcTraces.Find(pcTrace) != ARRAY_ELEMENT_NOT_FOUND)
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The set of joined bits the net's bit is in.
//
//////////////////////////////////////////////////////////////////////////
int CCircuitWiring::GetBitRoot(int iNet, size uiBit)
{
	return (int)mcBitParents.Find((size)masNets.Get(iNet)->iFirstBit + uiBit);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CCircuitWiring::NumLevelTraces(SWiringLevel* psLevel)
{
	return psLevel->pcCircuit->NumTraces();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the node is a wire rather than a port view.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::IsTraceNode(size uiNode)
{
	size			i;
	SWiringLevel*	psLevel;

	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		if ((uiNode >= psLevel->uiFirstNode) && (uiNode < psLevel->uiFirstNode + NumLevelTraces(psLevel) + psLevel->apcPortViews.NumElements()))
		{
			return uiNode < psLevel->uiFirstNode + NumLevelTraces(psLevel);
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the node is a detached wire.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::IsDetachedTraceNode(size uiNode)
{
	size			i;
	SWiringLevel*	psLevel;

	for (i = 0; i < masLevels.NumElements(); i++)
	{
		psLevel = masLevels.Get(i);
		if ((uiNode >= psLevel->uiFirstNode) && (uiNode < psLevel->uiFirstNode + NumLevelTraces(psLevel)))
		{
			return IsDetached(psLevel->pcCircuit->GetTrace(uiNode - psLevel->uiFirstNode));
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::IsDetached(CTraceView* pcTrace)
{
	return (mpapcDetachedTraces != NULL) && (mpapcDetachedTraces->Find(pcTrace) != ARRAY_ELEMENT_NOT_FOUND);
}


//////////////////////////////////////////////////////////////////////////
//
// A port view of a detached component.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitWiring::IsDetached(CPortView* pcPortView)
{
	return (mpapcDetachedComponents != NULL) && (mpapcDetachedComponents->Find(pcPortView->GetOwner()) != ARRAY_ELEMENT_NOT_FOUND);
}


//////////////////////////////////////////////////////////////////////////
//
// The node of the port view in the level, or -1.
//
//////////////////////////////////////////////////////////////////////////
int CCircuitWiring::GetPortViewNode(SWiringLevel* psLevel, CPortView* pcPortView)
{
	size	i;

	for (i = 0; i < psLevel->apcPortViews.NumElements(); i++)
	{
		if (psLevel->apcPortViews.GetPtr(i) == pcPortView)
		{
			return (int)(psLevel->uiFirstNode + NumLevelTraces(psLevel) + i);
		}
	}
	return -1;
}


//////////////////////////////////////////////////////////////////////////
//
// The net the port view in the level is on, or -1.
//
//////////////////////////////////////////////////////////////////////////
int CCircuitWiring::GetPortViewNet(SWiringLevel* psLevel, CPortView* pcPortView)
{
	int		iNode;

	iNode = GetPortViewNode(psLevel, pcPortView);
	if (iNode == -1)
	{
		return -1;
	}
	return GetNodeNet((size)iNode);
}


//////////////////////////////////////////////////////////////////////////
//
// The net the node is on, -1 if it's on none.
//
//////////////////////////////////////////////////////////////////////////
int CCircuitWiring::GetNodeNet(size uiNode)
{
	return masNodeNets.Get((int)mcParents.Find(uiNode))->iNet;
}

