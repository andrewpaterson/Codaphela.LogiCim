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
#ifndef __CIRCUIT_WIRING_H__
#define __CIRCUIT_WIRING_H__
#include "BaseLib/ArrayInt.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/UnionFind.h"
#include "ComponentView.h"
#include "TraceView.h"


class CCircuitView;
class CCircuitSimulation;


//One circuit on one view path of the circuits being wired.  Its wires and then its port views are nodes, numbered
//from uiFirstNode.  A level after the first is an instance (pcInstanceView) of a subcircuit in the circuit of its
//parent level.
struct SWiringLevel
{
	CViewPath*				pcViewPath;
	CCircuitView*			pcCircuit;
	CArrayPortViewPtr		apcPortViews;
	size					uiFirstNode;
	int						iParent;
	CCircuitInstanceView*	pcInstanceView;
};


//A net of the wiring: its bits, iBitWidth of them from iFirstBit of all the nets' bits (see FindBits), and the trace of
//each bit once they're made (see CreateNetTraces).
struct SWiringNet
{
	int32						iFirstBit;
	int32						iBitWidth;
	CArrayTraceViewTracePtr		apcTraces;
};


//What the wiring has found of a node's set of joined nodes, kept by its root node (see FindNets): the net it is, -1 if
//it's none, and the width of its widest port.
struct SWiringNodeNet
{
	int		iNet;
	int		iWidth;
};


typedef CArrayTemplate<SWiringLevel>	CArrayWiringLevel;
typedef CArrayTemplate<SWiringNet>		CArrayWiringNet;
typedef CArrayTemplate<SWiringNodeNet>	CArrayWiringNodeNet;


//Wires a circuit's views, and those of the subcircuits in it all the way down, in a circuit simulation, as Logicim's
//WireListFinder: the components must already be made for every path.  Nets are found across the levels in two
//steps.  Wires, port views and tunnels in a circuit, and the port view of each of an instance's pins with the port
//view of the pin inside its subcircuit, are joined into nets, each a bus as wide as its widest port view.  Then the
//bits of the nets that components join (a splitter joins each bit of its bus to a bit of one of its ends) are
//joined, and each set of joined bits gets one trace.  So a signal through a subcircuit's pin is one trace on both
//sides of it.  A plug joins the pins of two instances' connectors, which can be inside the instances (see CPlugView).  A
//hidden port view (a chip's power pin on its named rail, see CPortView::SetHidden) joins only the port
//views of its connection name: the rail's tunnels and supplies, and the other chips' pins on it.
//
//Rewire wires a running simulation again after its circuits have been edited.  The simulation must be of the path's
//circuit only: traces in it that end up with no ports and no wire are removed.
//
//Views can be detached (SetDetached), as the editor detaches the views being dragged: they join nothing.  A detached
//wire is on no net and loses its traces, and a detached component's ports come off their traces, though the component
//stays in the simulation.
class CCircuitWiring
{
protected:
	CCircuitSimulation*			mpcSimulation;
	CArrayWiringLevel			masLevels;
	size						muiNumNodes;
	CUnionFind					mcParents;
	CArrayWiringNodeNet			masNodeNets;
	size						muiNumNets;
	CArrayWiringNet				masNets;
	CUnionFind					mcBitParents;
	CArrayComponentViewPtr*		mpapcDetachedComponents;
	CArrayTraceViewPtr*			mpapcDetachedTraces;

public:
	void	Init(CCircuitSimulation* pcSimulation);
	void	Kill(void);

	void	SetDetached(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces);
	bool	Wire(CViewPath* pcViewPath, bool bStart);
	bool	Rewire(CViewPath* pcViewPath);

protected:
	bool	MakeTraces(CViewPath* pcViewPath, bool bReuse);
	bool	ConnectLevels(bool bStart);
	bool	JoinNodes(CViewPath* pcViewPath);
	bool	AddLevels(CViewPath* pcViewPath, int iParent, CCircuitInstanceView* pcInstanceView);
	void	JoinLevel(SWiringLevel* psLevel);
	void	JoinPins(SWiringLevel* psLevel);
	void	JoinPlugs(size uiLevel);
	void	GetPlugEndNodes(size uiLevel, CPlugView* pcPlug, size uiEnd, CArrayChars* paszNumbers, CArrayInt* paiNodes);
	size	FindChildLevel(size uiLevel, CCircuitInstanceView* pcInstanceView);
	bool	FindNets(void);
	void	FindBits(void);
	void	ReuseBitTraces(CArrayTraceViewTracePtr* papcBitTraces);
	void	AddBitTraces(CArrayTraceViewTracePtr* papcBitTraces);
	void	CreateNetTraces(CArrayTraceViewTracePtr* papcBitTraces);
	void	SetLevelTraces(SWiringLevel* psLevel);
	void	DisconnectLevel(SWiringLevel* psLevel);
	bool	ConnectLevel(SWiringLevel* psLevel, bool bStart);
	void	RemoveUnusedTraces(void);
	bool	IsNetTrace(CTrace* pcTrace);
	int		GetBitRoot(int iNet, size uiBit);
	size	NumLevelTraces(SWiringLevel* psLevel);
	bool	IsTraceNode(size uiNode);
	bool	IsDetachedTraceNode(size uiNode);
	bool	IsDetached(CTraceView* pcTrace);
	bool	IsDetached(CPortView* pcPortView);
	int		GetPortViewNode(SWiringLevel* psLevel, CPortView* pcPortView);
	int		GetPortViewNet(SWiringLevel* psLevel, CPortView* pcPortView);
	int		GetNodeNet(size uiNode);
};


#endif // __CIRCUIT_WIRING_H__

