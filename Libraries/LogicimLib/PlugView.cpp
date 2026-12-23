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
#include "BaseLib/StringHelper.h"
#include "BoardConnectors.h"
#include "CircuitView.h"
#include "ComponentPlacement.h"
#include "PlugView.h"


//Between a board's name and its connector's in an end's text, "Memory Board: J1".
#define PLUG_END_SEPARATOR	": "


static const char*	gaszPlugBoardAttributes[NUM_PLUG_ENDS] = { "board1", "board2" };
static const char*	gaszPlugConnectorAttributes[NUM_PLUG_ENDS] = { "connector1", "connector2" };
static const char*	gaszPlugEndProperties[NUM_PLUG_ENDS] = { "from", "to" };


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void SPlugEnd::Init(const char* szBoardName, const char* szConnectorName)
{
	szBoard.Init(szBoardName);
	szConnector.Init(szConnectorName);
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void SPlugEnd::Kill(void)
{
	szBoard.Kill();
	szConnector.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// "Memory Board: J1", as the properties show it.
//
//////////////////////////////////////////////////////////////////////////
void SPlugEnd::Append(CChars* pszDest)
{
	pszDest->Append(szBoard);
	pszDest->Append(PLUG_END_SEPARATOR);
	pszDest->Append(szConnector);
}


//////////////////////////////////////////////////////////////////////////
//
// The end the text (see Append) says; false, leaving it empty, if it says none.
// A board's name can have the separator in it, a connector's hasn't.
//
//////////////////////////////////////////////////////////////////////////
bool SPlugEnd::Parse(const char* szText)
{
	CChars	sz;
	size	uiSeparator;

	sz.Init(szText);
	uiSeparator = sz.FindFromEnd(PLUG_END_SEPARATOR);
	if (uiSeparator == ARRAY_ELEMENT_NOT_FOUND)
	{
		Init("", "");
	}
	else
	{
		szBoard.Init(szText, 0, uiSeparator);
		szConnector.Init(&szText[uiSeparator + StrLen(PLUG_END_SEPARATOR)]);
	}
	sz.Kill();
	return uiSeparator != ARRAY_ELEMENT_NOT_FOUND;
}


//////////////////////////////////////////////////////////////////////////
//
// A new plug, its box measured to fit its ends' names.
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, SPlugEnd* asEnds, CCircuitFonts* pcFonts)
{
	CComponentView::Init(x, y, eRotation, szName);
	InitEnds(asEnds);
	MeasureBox(pcFonts);
	AddShapes();
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, SPlugEnd* asEnds, SFloat64Bounds* psBox)
{
	CComponentView::Init(x, y, eRotation, szName);
	InitEnds(asEnds);
	msBox = *psBox;
	AddShapes();
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::InitEnds(SPlugEnd* asEnds)
{
	size	i;

	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		masEnds[i].Init(asEnds[i].szBoard.Text(), asEnds[i].szConnector.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::Kill(void)
{
	size	i;

	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		masEnds[i].Kill();
	}
	CComponentView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Its box, with its first end's name in the upper half and its second's in the
// lower.
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::AddShapes(void)
{
	size	i;
	CChars	sz;

	mcShapes.AddRectangle(msBox.sMinimum.x, msBox.sMinimum.y, msBox.sMaximum.x, msBox.sMaximum.y, true, true);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		sz.Init();
		masEnds[i].Append(&sz);
		mcShapes.AddText(0, ((i == 0) ? msBox.sMinimum.y : msBox.sMaximum.y) / 2, sz.Text(), CF_SansSerifBold, PLUG_FONT_SIZE, TA_Centre);
		sz.Kill();
	}
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The box about its position: as wide as its wider end's name and half a grid
// unit past it each side, and a line of text high for each end.
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::MeasureBox(CCircuitFonts* pcFonts)
{
	size				i;
	CChars				sz;
	SCircuitTextSize	sSize;
	float64				fHalfWidth;
	float64				fHeight;

	fHalfWidth = 0;
	fHeight = 0;
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		sz.Init();
		masEnds[i].Append(&sz);
		sSize = pcFonts->Measure(CF_SansSerifBold, PLUG_FONT_SIZE, sz.Text());
		sz.Kill();
		if (sSize.fWidth / 2 + 0.5 > fHalfWidth)
		{
			fHalfWidth = sSize.fWidth / 2 + 0.5;
		}
		if (sSize.fHeight > fHeight)
		{
			fHeight = sSize.fHeight;
		}
	}
	msBox.Init(SFloat64Vec2(-fHalfWidth, -fHeight), SFloat64Vec2(fHalfWidth, fHeight));
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
const char* CPlugView::GetType(void)
{
	return "Plug";
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::MakesComponent(void)
{
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
CCircuitComponent* CPlugView::CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies)
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
const char* CPlugView::GetXMLName(void) const
{
	return "Plug";
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
CPlugView* CPlugView::GetPlugView(void) { return this; }
SPlugEnd* CPlugView::GetEnd(size uiEnd) { return &masEnds[uiEnd]; }


//////////////////////////////////////////////////////////////////////////
//
// The instance in the plug's circuit that the end is on.  NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
CCircuitInstanceView* CPlugView::FindBoard(CCircuitView* pcCircuit, size uiEnd)
{
	size			i;
	CComponentView*	pcComponent;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcComponent = pcCircuit->GetComponent(i);
		if ((pcComponent->GetCircuitInstanceView() != NULL) && masEnds[uiEnd].szBoard.Equals(pcComponent->GetName()))
		{
			return pcComponent->GetCircuitInstanceView();
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Why the plug doesn't join its two connectors pin for pin, appended to
// pszDest, or false if it does.
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::AppendFault(CCircuitView* pcCircuit, CChars* pszDest)
{
	return AppendConnectorFault(pcCircuit, 0, pszDest) || AppendConnectorFault(pcCircuit, 1, pszDest) || AppendPinFault(pcCircuit, pszDest);
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::AppendConnectorFault(CCircuitView* pcCircuit, size uiEnd, CChars* pszDest)
{
	CCircuitInstanceView*	pcBoard;
	CArrayConnectorPin		asPins;
	bool					bFound;

	pcBoard = FindBoard(pcCircuit, uiEnd);
	if (pcBoard == NULL)
	{
		pszDest->Append("there's no ");
		pszDest->Append(masEnds[uiEnd].szBoard.Empty() ? "board" : masEnds[uiEnd].szBoard.Text());
		return true;
	}
	asPins.Init();
	bFound = GetConnectorPins(pcBoard->GetInstanceCircuitView(), masEnds[uiEnd].szConnector.Text(), &asPins);
	KillConnectorPins(&asPins);
	if (!bFound)
	{
		pszDest->Append(masEnds[uiEnd].szBoard);
		pszDest->Append(" has no connector ");
		pszDest->Append(masEnds[uiEnd].szConnector);
	}
	return !bFound;
}


//////////////////////////////////////////////////////////////////////////
//
// The first pin of either end that the other hasn't.
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::AppendPinFault(CCircuitView* pcCircuit, CChars* pszDest)
{
	CArrayConnectorPin	aasPins[NUM_PLUG_ENDS];
	CArrayChars			aaszNumbers[NUM_PLUG_ENDS];
	size				i;
	size				j;
	bool				bFault;

	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		aasPins[i].Init();
		aaszNumbers[i].Init();
		GetConnectorPins(FindBoard(pcCircuit, i)->GetInstanceCircuitView(), masEnds[i].szConnector.Text(), &aasPins[i]);
		for (j = 0; j < aasPins[i].NumElements(); j++)
		{
			aaszNumbers[i].Add(aasPins[i].Get(j)->szNumber.Text());
		}
	}
	bFault = false;
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		for (j = 0; (j < aaszNumbers[i].NumElements()) && !bFault; j++)
		{
			if (!aaszNumbers[1 - i].Contains(aaszNumbers[i].GetText(j)))
			{
				masEnds[1 - i].Append(pszDest);
				pszDest->Append(" has no pin ");
				pszDest->Append(aaszNumbers[i].GetText(j));
				bFault = true;
			}
		}
	}
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		aaszNumbers[i].Kill();
		KillConnectorPins(&aasPins[i]);
	}
	return bFault;
}


//////////////////////////////////////////////////////////////////////////
//
// Has the ends on the board of the old name be on the new one.  False if there
// were none, and nothing has changed.
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::FollowBoardName(const char* szOldName, const char* szNewName, CCircuitFonts* pcFonts)
{
	size	i;
	bool	bChanged;

	bChanged = false;
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		if (masEnds[i].szBoard.Equals(szOldName))
		{
			masEnds[i].szBoard.Set(szNewName);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		mcShapes.Clear();
		MeasureBox(pcFonts);
		AddShapes();
	}
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// A thick line to the middle of each board that is there.  The boards are drawn
// over it, so it ends at their boxes.
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::PaintLeads(CCircuitPainter* pcPainter, CCircuitView* pcCircuit)
{
	size			i;
	size			j;
	CComponentView*	pcComponent;
	SFloat64Bounds	sBox;
	SFloat64Vec2	sFrom;
	SFloat64Vec2	sTo;

	sFrom.Init(msPosition.x, msPosition.y);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		for (j = 0; j < pcCircuit->NumComponents(); j++)
		{
			pcComponent = pcCircuit->GetComponent(j);
			if ((pcComponent->GetCircuitInstanceView() != NULL) && masEnds[i].szBoard.Equals(pcComponent->GetName()) && pcComponent->GetBoundingBox(&sBox))
			{
				sTo = sBox.GetCentre();
				pcPainter->Line(sFrom.x, sFrom.y, sTo.x, sTo.y, PLUG_LEAD_WIDTH, pcPainter->GetColours()->msShapeBorder);
				break;
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	size	i;

	CComponentView::SaveXMLAttributes(pcWriter);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		pcWriter->Attribute(gaszPlugBoardAttributes[i], masEnds[i].szBoard.Text());
		pcWriter->Attribute(gaszPlugConnectorAttributes[i], masEnds[i].szConnector.Text());
	}
	SaveXMLBox(pcWriter, &msBox);
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::LoadXML(CMarkupTag* pcTag)
{
	int32			x;
	int32			y;
	ERotation		eRotation;
	char*			szName;
	SPlugEnd		asEnds[NUM_PLUG_ENDS];
	SFloat64Bounds	sBox;
	size			i;

	if (!LoadXMLPlacement(pcTag, &x, &y, &eRotation, &szName) || !LoadXMLBox(pcTag, &sBox))
	{
		return false;
	}
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		if ((pcTag->GetStringAttribute(gaszPlugBoardAttributes[i]) == NULL) || (pcTag->GetStringAttribute(gaszPlugConnectorAttributes[i]) == NULL))
		{
			return gcLogger.Error2(__METHOD__, " A [Plug] needs a [", gaszPlugBoardAttributes[i], "] and a [", gaszPlugConnectorAttributes[i], "].", NULL);
		}
	}
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Init(pcTag->GetStringAttribute(gaszPlugBoardAttributes[i]), pcTag->GetStringAttribute(gaszPlugConnectorAttributes[i]));
	}
	Init(x, y, eRotation, szName, asEnds, &sBox);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Kill();
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Each end is one of the connectors of the boards in the circuit, or the one it
// is on now if that isn't among them.
//
//////////////////////////////////////////////////////////////////////////
void CPlugView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CArrayChars		aszEnds;
	CArrayChars		aszConnectors;
	CComponentView*	pcComponent;
	SPlugEnd		sEnd;
	CChars			szEnd;
	size			i;
	size			j;

	CComponentView::GetProperties(pcProperties, psContext);
	aszEnds.Init();
	for (i = 0; (psContext->pcCircuit != NULL) && (i < psContext->pcCircuit->NumComponents()); i++)
	{
		pcComponent = psContext->pcCircuit->GetComponent(i);
		if (pcComponent->GetCircuitInstanceView() == NULL)
		{
			continue;
		}
		aszConnectors.Init();
		GetBoardConnectors(pcComponent->GetCircuitInstanceView()->GetInstanceCircuitView(), &aszConnectors);
		for (j = 0; j < aszConnectors.NumElements(); j++)
		{
			sEnd.Init(pcComponent->GetName(), aszConnectors.GetText(j));
			sEnd.Append(aszEnds.Add());
			sEnd.Kill();
		}
		aszConnectors.Kill();
	}
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		szEnd.Init();
		masEnds[i].Append(&szEnd);
		if (!aszEnds.Contains(szEnd.Text()))
		{
			aszEnds.Add(szEnd.Text());
		}
		pcProperties->AddChoice(gaszPlugEndProperties[i], &aszEnds, szEnd.Text());
		szEnd.Kill();
	}
	aszEnds.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SPlugEnd	asEnds[NUM_PLUG_ENDS];
	size		i;

	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Parse(pcProperties->GetText(gaszPlugEndProperties[i], ""));
	}
	Init(x, y, eRotation, pcProperties->GetText("name", ""), asEnds, psContext->pcFonts);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Kill();
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new between nothing: its ends are chosen in its properties.
//
//////////////////////////////////////////////////////////////////////////
bool CPlugView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	SPlugEnd	asEnds[NUM_PLUG_ENDS];
	size		i;

	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Init("", "");
	}
	Init(x, y, eRotation, "", asEnds, pcFonts);
	for (i = 0; i < NUM_PLUG_ENDS; i++)
	{
		asEnds[i].Kill();
	}
	return true;
}

