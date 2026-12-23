#include <math.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/ArrayInt.h"
#include "BaseLib/LogToMemory.h"
#include "BaseLib/UnionFind.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/TraceAutoConnector.h"
#include "TestLib/Assert.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CBufferView* AddAutoConnectBuffer(CCircuitView* pcCircuit, int32 x, int32 y, int iCount)
{
	CBufferView*	pcBuffer;

	pcBuffer = NewMalloc<CBufferView>();
	pcBuffer->Init(x, y, ROT_East, "", "LVC", false, iCount, 1);
	pcCircuit->Add(pcBuffer);
	return pcBuffer;
}


//////////////////////////////////////////////////////////////////////////
//
// The group each port is in, joined as Logicim's wiring joins them
// (CCircuitWiring::JoinLevel): wires that touch, ports on wires and ports
// at the same place.  Ports are numbered after the wires.
//
//////////////////////////////////////////////////////////////////////////
void GetAutoConnectGroups(CCircuitView* pcCircuit, CArrayPortViewPtr* papcPorts, CUnionFind* pcParents)
{
	size	i;
	size	j;
	size	uiTraces;

	papcPorts->Init();
	pcCircuit->CollectPortViews(papcPorts);
	uiTraces = pcCircuit->NumTraces();
	pcParents->Init();
	pcParents->AddNum(uiTraces + papcPorts->NumElements());
	for (i = 0; i < uiTraces; i++)
	{
		for (j = i + 1; j < uiTraces; j++)
		{
			if (pcCircuit->GetTrace(i)->Touches(pcCircuit->GetTrace(j)))
			{
				pcParents->Join(i, j);
			}
		}
	}
	for (i = 0; i < papcPorts->NumElements(); i++)
	{
		for (j = 0; j < uiTraces; j++)
		{
			if (pcCircuit->GetTrace(j)->Contains(papcPorts->GetPtr(i)->GetGridPosition()))
			{
				pcParents->Join(uiTraces + i, j);
			}
		}
		for (j = i + 1; j < papcPorts->NumElements(); j++)
		{
			if (papcPorts->GetPtr(i)->GetGridPosition() == papcPorts->GetPtr(j)->GetGridPosition())
			{
				pcParents->Join(uiTraces + i, uiTraces + j);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
int GetAutoConnectGroup(CCircuitView* pcCircuit, CArrayPortViewPtr* papcPorts, CUnionFind* pcParents, CPortView* pcPort)
{
	return (int)pcParents->Find(pcCircuit->NumTraces() + papcPorts->Find(pcPort));
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the two ports are joined by the circuit's wires.
//
//////////////////////////////////////////////////////////////////////////
bool AreAutoConnected(CCircuitView* pcCircuit, CPortView* pcPort1, CPortView* pcPort2)
{
	CArrayPortViewPtr	apcPorts;
	CUnionFind			cParents;
	bool				bResult;

	GetAutoConnectGroups(pcCircuit, &apcPorts, &cParents);
	bResult = GetAutoConnectGroup(pcCircuit, &apcPorts, &cParents, pcPort1) == GetAutoConnectGroup(pcCircuit, &apcPorts, &cParents, pcPort2);
	cParents.Kill();
	apcPorts.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// How many ports the port's group has.
//
//////////////////////////////////////////////////////////////////////////
size NumAutoConnectedPorts(CCircuitView* pcCircuit, CPortView* pcPort)
{
	CArrayPortViewPtr	apcPorts;
	CUnionFind			cParents;
	int					iGroup;
	size				i;
	size				uiPorts;

	GetAutoConnectGroups(pcCircuit, &apcPorts, &cParents);
	iGroup = GetAutoConnectGroup(pcCircuit, &apcPorts, &cParents, pcPort);
	uiPorts = 0;
	for (i = 0; i < apcPorts.NumElements(); i++)
	{
		if ((int)cParents.Find(pcCircuit->NumTraces() + i) == iGroup)
		{
			uiPorts++;
		}
	}
	cParents.Kill();
	apcPorts.Kill();
	return uiPorts;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether any wire goes into the component's box (its ports' ends aside).
//
//////////////////////////////////////////////////////////////////////////
bool IsAutoConnectThroughBox(CCircuitView* pcCircuit, CComponentView* pcComponent)
{
	SFloat64Bounds	sBox;
	size			i;
	CTraceView*		pcTrace;
	SInt32Vec2		sStart;
	SInt32Vec2		sEnd;
	SInt32Vec2		sPoint;
	int32			iSteps;
	int32			j;

	pcComponent->GetBoundingBox(&sBox);
	for (i = 0; i < pcCircuit->NumTraces(); i++)
	{
		pcTrace = pcCircuit->GetTrace(i);
		sStart = pcTrace->GetStart();
		sEnd = pcTrace->GetEnd();
		iSteps = abs(sEnd.x - sStart.x) + abs(sEnd.y - sStart.y);
		for (j = 0; j <= iSteps; j++)
		{
			sPoint.x = sStart.x + ((sEnd.x > sStart.x) ? j : ((sEnd.x < sStart.x) ? -j : 0));
			sPoint.y = sStart.y + ((sEnd.y > sStart.y) ? j : ((sEnd.y < sStart.y) ? -j : 0));
			if ((sPoint.x >= ceil(sBox.sMinimum.x)) && (sPoint.x <= floor(sBox.sMaximum.x)) && (sPoint.y >= ceil(sBox.sMinimum.y)) && (sPoint.y <= floor(sBox.sMaximum.y)))
			{
				return true;
			}
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The x of the first vertical wire, or -1000.
//
//////////////////////////////////////////////////////////////////////////
int32 GetAutoConnectVerticalX(CCircuitView* pcCircuit, size uiFirst)
{
	size			i;
	CTraceView*		pcTrace;

	for (i = uiFirst; i < pcCircuit->NumTraces(); i++)
	{
		pcTrace = pcCircuit->GetTrace(i);
		if ((pcTrace->GetStart().x == pcTrace->GetEnd().x) && (pcTrace->GetStart().y != pcTrace->GetEnd().y))
		{
			return pcTrace->GetStart().x;
		}
	}
	return -1000;
}


//////////////////////////////////////////////////////////////////////////
//
// An output to an input below and to the right turns down where its hint
// says: halfway, then a quarter of the way, across the gap between the
// buffers' boxes.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorBend(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	SFloat64Bounds			sFromBox;
	SFloat64Bounds			sToBox;
	size					uiNet;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 8, 1);
	pcFrom->GetBoundingBox(&sFromBox);
	pcTo->GetBoundingBox(&sToBox);

	cConnector.Init(&cCircuit);
	uiNet = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5));
	AssertTrue(cConnector.Connect());
	cConnector.Kill();
	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertSize(3, cCircuit.NumTraces());
	AssertInt((int32)floor(sFromBox.sMaximum.x + 0.5 * (sToBox.sMinimum.x - sFromBox.sMaximum.x) + 0.5), GetAutoConnectVerticalX(&cCircuit, 0));

	cCircuit.KillTraces();
	AssertSize(0, cCircuit.NumTraces());
	cConnector.Init(&cCircuit);
	uiNet = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.25));
	AssertTrue(cConnector.Connect());
	cConnector.Kill();
	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertInt((int32)floor(sFromBox.sMaximum.x + 0.25 * (sToBox.sMinimum.x - sFromBox.sMaximum.x) + 0.5), GetAutoConnectVerticalX(&cCircuit, 0));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A buffer in the way of the hinted route is gone round.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorObstacle(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	CBufferView*			pcInTheWay;
	size					uiNet;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);
	pcInTheWay = AddAutoConnectBuffer(&cCircuit, 10, 0, 3);

	cConnector.Init(&cCircuit);
	uiNet = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5));
	AssertTrue(cConnector.Connect());
	AssertSize(0, cConnector.NumUnconnected());
	cConnector.Kill();

	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertFalse(IsAutoConnectThroughBox(&cCircuit, pcInTheWay));
	AssertSize(2, NumAutoConnectedPorts(&cCircuit, pcTo->GetPortView((size)0)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Two nets that have to cross stay apart.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorCrossing(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcTop;
	CBufferView*			pcBottom;
	CBufferView*			pcTopTo;
	CBufferView*			pcBottomTo;
	size					uiNet1;
	size					uiNet2;

	cCircuit.Init();
	pcTop = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcBottom = AddAutoConnectBuffer(&cCircuit, 0, 10, 1);
	pcTopTo = AddAutoConnectBuffer(&cCircuit, 20, 10, 1);
	pcBottomTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);

	cConnector.Init(&cCircuit);
	uiNet1 = cConnector.AddNet();
	uiNet2 = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet1, pcTop->GetPortView((size)1), pcTopTo->GetPortView((size)0), 0.5));
	AssertSize(1, cConnector.AddConnection(uiNet2, pcBottom->GetPortView((size)1), pcBottomTo->GetPortView((size)0), 0.5));
	AssertTrue(cConnector.Connect());
	cConnector.Kill();

	AssertTrue(AreAutoConnected(&cCircuit, pcTop->GetPortView((size)1), pcTopTo->GetPortView((size)0)));
	AssertTrue(AreAutoConnected(&cCircuit, pcBottom->GetPortView((size)1), pcBottomTo->GetPortView((size)0)));
	AssertFalse(AreAutoConnected(&cCircuit, pcTop->GetPortView((size)1), pcBottom->GetPortView((size)1)));
	AssertSize(2, NumAutoConnectedPorts(&cCircuit, pcTop->GetPortView((size)1)));
	AssertSize(2, NumAutoConnectedPorts(&cCircuit, pcBottom->GetPortView((size)1)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Four outputs to four inputs down and to the right as a run: each its own
// net, each turning down at its own x.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorRun(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	size					auiNets[4];
	size					uiRun;
	size					i;
	size					j;
	CArrayInt				aiBends;
	CTraceView*				pcTrace;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 4);
	pcTo = AddAutoConnectBuffer(&cCircuit, 24, 14, 4);

	cConnector.Init(&cCircuit);
	uiRun = cConnector.AddRun();
	for (i = 0; i < 4; i++)
	{
		auiNets[i] = cConnector.AddNet();
		AssertSize(i, cConnector.AddConnection(auiNets[i], pcFrom->GetPortView(4 + i), pcTo->GetPortView(i), 0.5, (int)uiRun));
	}
	AssertTrue(cConnector.Connect());
	cConnector.Kill();

	for (i = 0; i < 4; i++)
	{
		AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView(4 + i), pcTo->GetPortView(i)));
		AssertSize(2, NumAutoConnectedPorts(&cCircuit, pcTo->GetPortView(i)));
	}

	aiBends.Init();
	for (i = 0; i < cCircuit.NumTraces(); i++)
	{
		pcTrace = cCircuit.GetTrace(i);
		if ((pcTrace->GetStart().x == pcTrace->GetEnd().x) && (pcTrace->GetStart().y != pcTrace->GetEnd().y))
		{
			for (j = 0; j < aiBends.NumElements(); j++)
			{
				AssertFalse(aiBends.GetValue(j) == pcTrace->GetStart().x);
			}
			aiBends.Add(pcTrace->GetStart().x);
		}
	}
	AssertSize(4, aiBends.NumElements());
	AssertSize(12, cCircuit.NumTraces());
	aiBends.Kill();

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Nets and runs found by the caller's keys: the same key is the same net
// or run, a run named by the two buffers is stepped as a stair as one
// added with AddRun is, and a run that gets only one connection still
// routes it.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorKeys(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	CBufferView*			pcLone;
	CBufferView*			pcLoneTo;
	int						aiKeys[4];
	size					auiNets[4];
	size					uiRun;
	size					uiLoneRun;
	size					uiLone;
	size					i;
	size					j;
	CArrayInt				aiBends;
	CTraceView*				pcTrace;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 4);
	pcTo = AddAutoConnectBuffer(&cCircuit, 24, 14, 4);
	pcLone = AddAutoConnectBuffer(&cCircuit, 0, 30, 1);
	pcLoneTo = AddAutoConnectBuffer(&cCircuit, 24, 30, 1);

	cConnector.Init(&cCircuit);
	for (i = 0; i < 4; i++)
	{
		auiNets[i] = cConnector.FindOrAddNet(&aiKeys[i]);
		AssertSize(i, auiNets[i]);
	}
	for (i = 0; i < 4; i++)
	{
		AssertSize(auiNets[i], cConnector.FindOrAddNet(&aiKeys[i]));
	}
	uiRun = cConnector.FindOrAddRun(pcFrom, pcTo);
	AssertSize(uiRun, cConnector.FindOrAddRun(pcFrom, pcTo));
	uiLoneRun = cConnector.FindOrAddRun(pcLone, pcLoneTo);
	AssertFalse(uiLoneRun == uiRun);
	AssertFalse(uiLoneRun == cConnector.FindOrAddRun(pcLoneTo, pcLone));

	for (i = 0; i < 4; i++)
	{
		AssertSize(i, cConnector.AddConnection(auiNets[i], pcFrom->GetPortView(4 + i), pcTo->GetPortView(i), 0.5, (int)cConnector.FindOrAddRun(pcFrom, pcTo)));
	}
	uiLone = cConnector.AddConnection(cConnector.FindOrAddNet(pcLone), pcLone->GetPortView((size)1), pcLoneTo->GetPortView((size)0), 0.5, (int)uiLoneRun);
	AssertSize(4, uiLone);
	AssertTrue(cConnector.Connect());
	for (i = 0; i < 5; i++)
	{
		AssertTrue(cConnector.IsConnected(i));
	}
	AssertFalse(cConnector.IsConnected(ARRAY_ELEMENT_NOT_FOUND));
	cConnector.Kill();

	for (i = 0; i < 4; i++)
	{
		AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView(4 + i), pcTo->GetPortView(i)));
	}
	AssertTrue(AreAutoConnected(&cCircuit, pcLone->GetPortView((size)1), pcLoneTo->GetPortView((size)0)));

	//The run's vertical wires are stepped apart.
	aiBends.Init();
	for (i = 0; i < cCircuit.NumTraces(); i++)
	{
		pcTrace = cCircuit.GetTrace(i);
		if ((pcTrace->GetStart().x == pcTrace->GetEnd().x) && (pcTrace->GetStart().y != pcTrace->GetEnd().y) && (pcTrace->GetStart().y < 20) && (pcTrace->GetEnd().y < 20))
		{
			for (j = 0; j < aiBends.NumElements(); j++)
			{
				AssertFalse(aiBends.GetValue(j) == pcTrace->GetStart().x);
			}
			aiBends.Add(pcTrace->GetStart().x);
		}
	}
	AssertSize(4, aiBends.NumElements());
	aiBends.Kill();

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// One output to three inputs: each input joins the wires already routed.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorFanOut(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			apcTo[3];
	size					uiNet;
	size					i;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 6, 1);
	apcTo[0] = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);
	apcTo[1] = AddAutoConnectBuffer(&cCircuit, 20, 6, 1);
	apcTo[2] = AddAutoConnectBuffer(&cCircuit, 20, 12, 1);

	cConnector.Init(&cCircuit);
	uiNet = cConnector.AddNet();
	for (i = 0; i < 3; i++)
	{
		AssertSize(i, cConnector.AddConnection(uiNet, apcTo[i]->GetPortView((size)0), pcFrom->GetPortView((size)1), 0.5));
	}
	AssertTrue(cConnector.Connect());
	cConnector.Kill();

	AssertSize(4, NumAutoConnectedPorts(&cCircuit, pcFrom->GetPortView((size)1)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A wire already in the circuit that isn't on a net being connected is
// kept clear of; one on a port of the net is joined.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorExisting(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	CBufferView*			pcOther;
	CTraceView*				pcForeign;
	SInt32Vec2				sOutput;
	size					uiNet;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);
	pcOther = AddAutoConnectBuffer(&cCircuit, 0, 10, 1);

	//A foreign wire across the way, and a stub on the from port.
	pcForeign = cCircuit.AddTrace(10, -6, 10, 6);
	sOutput = pcFrom->GetPortView((size)1)->GetGridPosition();
	cCircuit.AddTrace(sOutput.x, sOutput.y, sOutput.x + 2, sOutput.y);

	cConnector.Init(&cCircuit);
	uiNet = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet, pcTo->GetPortView((size)0), pcFrom->GetPortView((size)1), TRACE_AUTO_CONNECT_NO_BEND));
	AssertSize(1, cConnector.AddConnection(uiNet, pcOther->GetPortView((size)1), pcTo->GetPortView((size)0), TRACE_AUTO_CONNECT_NO_BEND));
	AssertTrue(cConnector.Connect());
	cConnector.Kill();

	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertTrue(AreAutoConnected(&cCircuit, pcOther->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertSize(3, NumAutoConnectedPorts(&cCircuit, pcTo->GetPortView((size)0)));
	AssertTrue(cCircuit.GetTrace(0) == pcForeign);

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A port can't be on two nets.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorErrors(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	size					uiNet1;
	size					uiNet2;
	CLogToMemory			cMemoryLog;
	char					szLogText[1024];
	size					uiOtherNet;
	size					uiNoNet;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);

	cConnector.Init(&cCircuit);
	uiNet1 = cConnector.AddNet();
	uiNet2 = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet1, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5));
	cMemoryLog.Start(true);
	uiOtherNet = cConnector.AddConnection(uiNet2, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5);
	uiNoNet = cConnector.AddConnection(7, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5);
	cMemoryLog.Stop(szLogText, 1024);
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, uiOtherNet);
	AssertSize(ARRAY_ELEMENT_NOT_FOUND, uiNoNet);
	AssertTrue(strstr(szLogText, "is already on another net.") != NULL);
	AssertTrue(strstr(szLogText, "There is no net [7].") != NULL);
	AssertSize(1, cConnector.NumConnections());
	cConnector.Kill();

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Two columns of four ports facing each other three grid units apart,
// each port wired to the other column's in the opposite order.  The cells
// in front of the ports are kept for them, which is all of the gap but
// the row between the middle two ports: the outer two nets go round the
// buffers, but the middle two both have to change over in that row, so
// one of them can't be wired, and where it's blocked is in the gap.
// Further apart they all wire.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorBlocked(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	size					uiPass;
	size					i;
	int32					iFromX;
	int32					iToX;
	SInt32Vec2				sPlace;
	size					uiBlocked;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 4);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 4);
	iFromX = pcFrom->GetPortView((size)4)->GetGridPosition().x;
	iToX = pcTo->GetPortView((size)0)->GetGridPosition().x;
	AssertInt(2, pcFrom->GetPortView((size)6)->GetGridPosition().y - pcFrom->GetPortView((size)5)->GetGridPosition().y);

	for (uiPass = 0; uiPass < 2; uiPass++)
	{
		//Three apart, then eleven.
		pcTo->SetPosition(20 + iFromX + 3 + (int32)uiPass * 8 - iToX, 0);
		cCircuit.KillTraces();

		cConnector.Init(&cCircuit);
		for (i = 0; i < 4; i++)
		{
			AssertSize(i, cConnector.AddConnection(cConnector.AddNet(), pcFrom->GetPortView(4 + i), pcTo->GetPortView(3 - i), 0.5));
		}
		if (uiPass == 0)
		{
			AssertFalse(cConnector.Connect());
			AssertTrue(cConnector.NumUnconnected() >= 1);
			uiBlocked = 0;
			for (i = 0; i < 4; i++)
			{
				if (cConnector.IsConnected(i))
				{
					AssertFalse(cConnector.GetBlockedPlace(i, &sPlace));
					AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView(4 + i), pcTo->GetPortView(3 - i)));
				}
				else
				{
					AssertTrue(cConnector.GetBlockedPlace(i, &sPlace));
					AssertTrue((sPlace.x > iFromX) && (sPlace.x < iFromX + 3));
					AssertFalse(AreAutoConnected(&cCircuit, pcFrom->GetPortView(4 + i), pcTo->GetPortView(3 - i)));
					uiBlocked++;
				}
			}
			AssertSize(cConnector.NumUnconnected(), uiBlocked);
			AssertFalse(cConnector.GetBlockedPlace(4, &sPlace));
		}
		else
		{
			AssertTrue(cConnector.Connect());
			for (i = 0; i < 4; i++)
			{
				AssertFalse(cConnector.GetBlockedPlace(i, &sPlace));
				AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView(4 + i), pcTo->GetPortView(3 - i)));
				AssertSize(2, NumAutoConnectedPorts(&cCircuit, pcTo->GetPortView(3 - i)));
			}
		}
		cConnector.Kill();
	}

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A port with a port that isn't being connected right in front of it is
// shut in: nothing can be wired to it, and there's no place to make room
// (nothing that could be moved is in the way).  The search for it gives
// up without going over the whole circuit (see
// CTraceAutoConnector::IsShutOut); the other connection is still wired.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorShutIn(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	CBufferView*			pcInFront;
	SInt32Vec2				sIn;
	SInt32Vec2				sOut;
	SInt32Vec2				sPlace;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 2);
	pcTo = AddAutoConnectBuffer(&cCircuit, 90, 0, 2);
	pcInFront = AddAutoConnectBuffer(&cCircuit, 60, 0, 1);
	sIn = pcTo->GetPortView((size)0)->GetGridPosition();
	sOut = pcInFront->GetPortView((size)1)->GetGridPosition();
	pcInFront->SetPosition(60 + sIn.x - 1 - sOut.x, sIn.y - sOut.y);
	sOut = pcInFront->GetPortView((size)1)->GetGridPosition();
	AssertInt(sIn.x - 1, sOut.x);
	AssertInt(sIn.y, sOut.y);

	cConnector.Init(&cCircuit);
	AssertSize(0, cConnector.AddConnection(cConnector.AddNet(), pcFrom->GetPortView((size)2), pcTo->GetPortView((size)0), 0.5));
	AssertSize(1, cConnector.AddConnection(cConnector.AddNet(), pcFrom->GetPortView((size)3), pcTo->GetPortView((size)1), 0.5));
	AssertFalse(cConnector.Connect());
	AssertSize(1, cConnector.NumUnconnected());
	AssertFalse(cConnector.IsConnected(0));
	AssertTrue(cConnector.IsConnected(1));
	AssertFalse(cConnector.GetBlockedPlace(0, &sPlace));
	AssertFalse(cConnector.GetBlockedPlace(1, &sPlace));
	cConnector.Kill();

	AssertFalse(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)2), pcTo->GetPortView((size)0)));
	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)3), pcTo->GetPortView((size)1)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A component with its port on another's port faces into the other (a
// tunnel on a pin): its way out goes through the other's body but stops
// at the other's ports, whichever of the two is first in the circuit, so
// the other's port on the far side keeps the cell in front of it.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorPortOnPort(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcOnPort;
	CBufferView*			pcHost;
	CBufferView*			pcTo;
	SInt32Vec2				sIn;
	SInt32Vec2				sOut;
	size					uiNet1;
	size					uiNet2;

	cCircuit.Init();
	pcOnPort = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcHost = AddAutoConnectBuffer(&cCircuit, 10, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 30, 0, 1);
	sIn = pcHost->GetPortView((size)0)->GetGridPosition();
	sOut = pcOnPort->GetPortView((size)1)->GetGridPosition();
	pcOnPort->SetPosition(sIn.x - sOut.x, sIn.y - sOut.y);
	AssertInt(sIn.x, pcOnPort->GetPortView((size)1)->GetGridPosition().x);
	AssertInt(sIn.y, pcOnPort->GetPortView((size)1)->GetGridPosition().y);
	AssertInt(sIn.y, pcHost->GetPortView((size)1)->GetGridPosition().y);

	cConnector.Init(&cCircuit);
	uiNet1 = cConnector.AddNet();
	uiNet2 = cConnector.AddNet();
	AssertSize(0, cConnector.AddConnection(uiNet1, pcOnPort->GetPortView((size)1), pcHost->GetPortView((size)0), 0.5));
	AssertSize(1, cConnector.AddConnection(uiNet2, pcHost->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5));
	AssertTrue(cConnector.Connect());
	AssertSize(0, cConnector.NumUnconnected());
	cConnector.Kill();

	AssertTrue(AreAutoConnected(&cCircuit, pcOnPort->GetPortView((size)1), pcHost->GetPortView((size)0)));
	AssertTrue(AreAutoConnected(&cCircuit, pcHost->GetPortView((size)1), pcTo->GetPortView((size)0)));
	AssertFalse(AreAutoConnected(&cCircuit, pcHost->GetPortView((size)0), pcHost->GetPortView((size)1)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A net's wires that end in cells beside each other, one from each port,
// aren't joined, so they're wired together.
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnectorGap(void)
{
	CCircuitView			cCircuit;
	CTraceAutoConnector		cConnector;
	CBufferView*			pcFrom;
	CBufferView*			pcTo;
	SInt32Vec2				sOut;
	SInt32Vec2				sIn;

	cCircuit.Init();
	pcFrom = AddAutoConnectBuffer(&cCircuit, 0, 0, 1);
	pcTo = AddAutoConnectBuffer(&cCircuit, 20, 0, 1);
	sOut = pcFrom->GetPortView((size)1)->GetGridPosition();
	sIn = pcTo->GetPortView((size)0)->GetGridPosition();
	AssertInt(sOut.y, sIn.y);
	cCircuit.AddTrace(sOut.x, sOut.y, sOut.x + 5, sOut.y);
	cCircuit.AddTrace(sOut.x + 6, sOut.y, sIn.x, sIn.y);
	AssertFalse(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));

	cConnector.Init(&cCircuit);
	AssertSize(0, cConnector.AddConnection(cConnector.AddNet(), pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0), 0.5));
	AssertTrue(cConnector.Connect());
	cConnector.Kill();

	AssertTrue(AreAutoConnected(&cCircuit, pcFrom->GetPortView((size)1), pcTo->GetPortView((size)0)));

	cCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestTraceAutoConnector(void)
{
	BeginTests();

	TestTraceAutoConnectorBend();
	TestTraceAutoConnectorObstacle();
	TestTraceAutoConnectorCrossing();
	TestTraceAutoConnectorRun();
	TestTraceAutoConnectorKeys();
	TestTraceAutoConnectorFanOut();
	TestTraceAutoConnectorExisting();
	TestTraceAutoConnectorErrors();
	TestTraceAutoConnectorBlocked();
	TestTraceAutoConnectorShutIn();
	TestTraceAutoConnectorPortOnPort();
	TestTraceAutoConnectorGap();

	TestStatistics();
}

