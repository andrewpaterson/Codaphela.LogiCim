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
#ifndef __TRACE_AUTO_CONNECTOR_H__
#define __TRACE_AUTO_CONNECTOR_H__
#include "BaseLib/ArrayInt.h"
#include "BaseLib/ArraySize.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/HashMapTemplate.h"
#include "CircuitView.h"
#include "Rotation.h"


//A connection with no hint takes the cheapest route.
#define TRACE_AUTO_CONNECT_NO_BEND		-1.0


//The costs of a route, in tenths of a grid unit of wire.
#define TRACE_AUTO_CONNECT_STEP_COST	10
#define TRACE_AUTO_CONNECT_BEND_COST	40
#define TRACE_AUTO_CONNECT_CROSS_COST	30
#define TRACE_AUTO_CONNECT_NEAR_COST	4
#define TRACE_AUTO_CONNECT_HINT_COST	6
#define TRACE_AUTO_CONNECT_HINT_LIMIT	60
#define TRACE_AUTO_CONNECT_RIP_COST		200
#define TRACE_AUTO_CONNECT_CROWD_COST	4


//How many cells straight out in front of a port are kept for its net.
#define TRACE_AUTO_CONNECT_APPROACH		1


//A search that has taken TRACE_AUTO_CONNECT_BACK_AFTER states off its heap asks whether its goal can be reached at all
//(see CTraceAutoConnector::IsShutOut), which looks at up to TRACE_AUTO_CONNECT_BACK_LIMIT states.
#define TRACE_AUTO_CONNECT_BACK_AFTER	4096
#define TRACE_AUTO_CONNECT_BACK_LIMIT	4096


//The grid margin around everything in the circuit that routes can use.
#define TRACE_AUTO_CONNECT_MARGIN		8

//Which neighbours a cell's wires go on into: the one on its right and the one below it.
#define TRACE_AUTO_CONNECT_LINK_RIGHT	1
#define TRACE_AUTO_CONNECT_LINK_DOWN	2


//A port to be wired to another on the same net.  A connection leaves its from port in the direction the port faces
//out of its component (across the nearest edge of its box) and its first change of direction is at its bend: that
//fraction of the way across the gap between the two components' facing edges (not the ports), plus its offset in
//its run.  It ends on its to port, or on a wire of its net that is already joined to its to port.
struct STraceAutoConnection
{
	size			uiNet;
	CPortView*		pcFrom;
	CPortView*		pcTo;
	float64			fBend;
	size			uiRun;  //ARRAY_ELEMENT_NOT_FOUND if it isn't in one.
	bool			bHorizontal;
	int32			iBend;
	bool			bHasBend;
	bool			bConnected;
	int32			iLength;
	bool			bFailed;			//A plain search for it found no way: it can't until the way is cleared or its net
	size			uiFailedRips;		//has more wires to end on, so it isn't searched for again until then (the rips
	int				iFailedNetWires;	//and the net's wires when it failed).
	bool			bBlocked;			//Left unconnected, and where another net's wire is in its way (see
	SInt32Vec2		sBlocked;			//CTraceAutoConnector::GetBlockedPlace).
};


typedef CArrayTemplate<STraceAutoConnection>	CArrayTraceAutoConnection;


//A port being connected and its net, in the order the ports were added.
struct STraceAutoConnectPort
{
	CPortView*	pcPort;
	size		uiNet;
};


typedef CArrayTemplate<STraceAutoConnectPort>	CArrayTraceAutoConnectPort;


//The pair of keys a caller names a run by (see CTraceAutoConnector::FindOrAddRun).
struct STraceAutoConnectRunKey
{
	void*	pvFrom;
	void*	pvTo;
};


struct STraceAutoConnectHeapNode
{
	int32	iCost;
	int32	iState;
};


//One search for a connection's route (see CTraceAutoConnector::Route): the cells it starts from and goes to, the way
//it leaves the start and must arrive at the target, and whether it's ripping.
struct STraceAutoConnectSearch
{
	STraceAutoConnection*	psConnection;
	bool					bRipping;
	int						iStart;
	int						iTarget;
	SInt32Vec2				sTarget;
	int						iFacing;
	int						iArriving;
};


typedef CArrayTemplate<STraceAutoConnectHeapNode>	CArrayTraceAutoConnectHeapNode;


//Wires ports together in a circuit view, as straight horizontal and vertical traces that keep off the components and
//off the other nets, so Logicim's wiring (see CCircuitWiring) joins exactly the ports of each net.  A route may cross
//another net's wire, as wires that cross without an end on each other aren't joined, but it never runs along it,
//turns or ends on it, or passes over a port that isn't on its net.  Wires already in the circuit stay: one touching
//a port of a net is that net's (a connection can end on it) and the others are kept clear of.
//
//The connections of a run (a bus: several nets between the same components) are routed one after another with their
//bends stepped apart, so they turn in a stair and don't cross each other.  Runs are routed shortest first, then the
//connections that aren't in one, shortest first.  A connection is routed by a search of the grid that charges for
//length, turns, crossings, running beside a component, running right beside another net's wire (unless they're in
//the same run, which is meant to be a bundle) and for its turn being away from its bend.  A connection that
//can't be routed is tried again through the other nets' new wires (at a cost); the nets it went through are ripped
//up, it's routed, and they're routed again.  A connection that still can't be routed is left unconnected and the
//others are still routed.  Where it's another net's wire that is in its way there are more wires than room, and
//GetBlockedPlace gives the place, for whoever placed the components to make room there and connect again.
//
//It's used to wire a circuit made from somewhere else (a KiCad schematic) and to rewire a component's connections
//when it is moved.
class CTraceAutoConnector
{
protected:
	CCircuitView*					mpcCircuit;
	CArrayTraceAutoConnection		masConnections;
	size							muiNumNets;
	size							muiNumRuns;
	CArrayTraceAutoConnectPort		masPorts;
	CHashMapTemplate<CPortView*, size>						mcPortIndices;  //A port to its index in masPorts.
	CHashMapTemplate<CComponentView*, SFloat64Bounds>		mcBoxes;        //A component to the box of its own it keeps clear (see SetComponentBox).
	CHashMapTemplate<void*, size>							mcNetKeys;      //A caller's key to its net (see FindOrAddNet).
	CHashMapTemplate<STraceAutoConnectRunKey, size>			mcRunKeys;      //A caller's pair of keys to its run (see FindOrAddRun).

	SInt32Vec2						msGridMinimum;
	int32							miGridWidth;
	int32							miGridHeight;
	CArrayInt						maiOwners;
	CArrayInt						maiHorizontal;
	CArrayInt						maiVertical;
	CArrayInt						maiLinks;  //TRACE_AUTO_CONNECT_LINK_ flags: the neighbours the cell's wires go on into.
	CArrayInt						maiNodes;
	CArrayInt						maiNear;

	CArrayInt						maiCosts;
	CArrayInt						maiFrom;
	CArrayInt						maiStamps;
	int								miStamp;
	CArrayTraceAutoConnectHeapNode	masHeap;
	CArrayInt						maiGoalStamps;
	CArrayInt						maiGoalQueue;
	CArrayInt						maiBackStamps;
	CArrayInt						maiBackQueue;

	CArrayTraceViewPtr				mapcAddedTraces;
	CArrayInt						maiAddedTraceNets;
	CArrayInt						maiNetsWithExisting;
	CArrayInt						maiNetRuns;
	CArrayInt						maiNetWires;  //Of each net, how many routes have been added for it.
	size							muiRips;      //How many nets have been ripped up.

	//The arrays' elements, read directly in the search.  Set by Connect once the arrays are made.
	int*							mpiOwners;
	int*							mpiHorizontal;
	int*							mpiVertical;
	int*							mpiNodes;
	int*							mpiNear;
	int*							mpiCosts;
	int*							mpiFrom;
	int*							mpiStamps;
	int*							mpiGoalStamps;
	int*							mpiNetRuns;

public:
	void			Init(CCircuitView* pcCircuit);
	void			Kill(void);

	size			AddNet(void);
	size			FindOrAddNet(void* pvKey);
	size			AddRun(void);
	size			FindOrAddRun(void* pvFrom, void* pvTo);
	size			AddConnection(size uiNet, CPortView* pcFrom, CPortView* pcTo, float64 fBend, size uiRun = ARRAY_ELEMENT_NOT_FOUND);

	void			SetComponentBox(CComponentView* pcComponent, SFloat64Bounds* psBox);
	bool			Connect(void);

	size			NumConnections(void) const;
	bool			IsConnected(size uiIndex);
	size			NumUnconnected(void);
	bool			GetBlockedPlace(size uiIndex, SInt32Vec2* psPlace);

	static int		GetPortFacing(CPortView* pcPortView);

protected:
	bool			GetComponentBox(CComponentView* pcComponent, SFloat64Bounds* psBox);
	bool			AddPort(CPortView* pcPortView, size uiNet);
	int				GetPortNet(CPortView* pcPortView);
	void			DropLoneRuns(void);
	void			InitNets(void);
	void			InitSearch(void);
	void			RipAndReroute(CArraySize* pauiOrder, CArraySize* pauiFailed);
	void			InitGrid(void);
	void			CreateGrid(void);
	void			MarkComponents(void);
	void			MarkPorts(void);
	void			MarkExistingTraces(void);
	void			GroupExistingTraces(CArraySize* pauiParents);
	void			GetExistingGroupNets(CArraySize* pauiParents, CArrayInt* paiGroupNets);
	void			MarkTrace(int32 iX0, int32 iY0, int32 iX1, int32 iY1, int iNet);
	void			CalculateBends(void);
	void			CalculateRunBends(size uiRun);
	int32			MeasureRun(CArraySize* pauiMembers, int32* piAcross, int32* piAlong);
	void			SortConnections(CArraySize* pauiOrder);
	void			GetRunsByLength(CArraySize* pauiRuns);
	void			AddRunInStairOrder(size uiRun, CArraySize* pauiOrder);
	void			AddSinglesByLength(CArraySize* pauiOrder);
	bool			IsInRun(STraceAutoConnection* psConnection);
	bool			Route(STraceAutoConnection* psConnection, bool bRipping, CArrayInt* paiConflicts, int* piConflictCell = NULL);
	void			FindBlockedPlaces(void);
	void			ExpandRoute(STraceAutoConnectSearch* psSearch, STraceAutoConnectHeapNode* psNode);
	bool			IsShutOut(STraceAutoConnectSearch* psSearch);
	void			AddBackState(int iState);
	void			AddRoute(int iGoalState, int iNet);
	int				CollectConflicts(int iGoalState, int iNet, CArrayInt* paiConflicts);
	bool			AddConflict(int iOccupant, int iNet, CArrayInt* paiConflicts);
	void			RipNet(int iNet);
	void			CacheArrays(void);
	bool			IsRippable(int iOccupant);
	bool			CanPassRipping(int iCell, int iNet, bool bHorizontal);
	bool			CanNodeRipping(int iCell, int iNet);

	bool			IsInGrid(int32 x, int32 y);
	int				GetCell(int32 x, int32 y);
	int				GetCell(SInt32Vec2 sPosition);
	bool			CanPass(int iCell, int iNet, bool bHorizontal);
	bool			CanNode(int iCell, int iNet);
	bool			IsLinked(int iCell, int iNewCell, int iAxis, int iNet);
	void			MarkGoal(int iTarget, int iNet);
	bool			IsGoal(int iCell);
	int				GetStepCost(STraceAutoConnection* psConnection, int iCell, int iDirection);
	bool			IsCrowding(int iOccupant, int iNet);
	int				GetHeuristic(int iCell, SInt32Vec2 sTarget);

	void			PushHeap(int32 iCost, int32 iState);
	bool			PopHeap(STraceAutoConnectHeapNode* psNode);
	void			SetVisited(int iState, int32 iCost, int32 iFrom);
	bool			IsVisited(int iState);
};


#endif // __TRACE_AUTO_CONNECTOR_H__

