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
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/SegmentDisplay.h"
#include "CircuitPainter.h"
#include "ComponentPlacement.h"
#include "ComponentProperties.h"
#include "SegmentDisplayView.h"


#define SEGMENT_LINE_WIDTH		4.0
#define SEGMENT_PORT_FONT_SIZE	8.0
#define SEGMENT_DIGIT_WIDTH		5


//Where each segment runs in a digit two wide and four high about its middle, and the dot.
struct SSegmentLine
{
	float32	x0;
	float32	y0;
	float32	x1;
	float32	y1;
};


static SSegmentLine gasSevenSegmentLines[] =
{
	{ -0.8f, -2, 0.8f, -2 }, { 1, -1.8f, 1, -0.2f }, { 1, 0.2f, 1, 1.8f }, { -0.8f, 2, 0.8f, 2 }, { -1, 0.2f, -1, 1.8f }, { -1, -1.8f, -1, -0.2f }, { -0.8f, 0, 0.8f, 0 }, { 1.6f, 2, 1.7f, 2 },
};


//G, H and J are the upper three inner ones from the left, L, M and N the lower three from the right, and K and P the right
//and left halves of the middle, as a Kingbright KCPSA04's are.
static SSegmentLine gasFourteenSegmentLines[] =
{
	{ -0.8f, -2, 0.8f, -2 }, { 1, -1.8f, 1, -0.2f }, { 1, 0.2f, 1, 1.8f }, { -0.8f, 2, 0.8f, 2 }, { -1, 0.2f, -1, 1.8f }, { -1, -1.8f, -1, -0.2f },
	{ -0.7f, -1.7f, -0.2f, -0.3f }, { 0, -1.7f, 0, -0.3f }, { 0.7f, -1.7f, 0.2f, -0.3f }, { 0.2f, 0, 0.8f, 0 }, { 0.7f, 1.7f, 0.2f, 0.3f }, { 0, 1.7f, 0, 0.3f }, { -0.7f, 1.7f, -0.2f, 0.3f }, { -0.8f, 0, -0.2f, 0 }, { 1.6f, 2, 1.7f, 2 },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, int32 iDigits, bool bFourteen, bool bCommonAnode)
{
	int32	iRight;
	int32	iHeight;
	int32	i;

	CUnpoweredView::Init(x, y, eRotation, szName);
	miDigits = iDigits;
	mbFourteen = bFourteen;
	mbCommonAnode = bCommonAnode;

	iRight = miDigits * SEGMENT_DIGIT_WIDTH + 4;
	iHeight = (int32)(NumSegments() + 1) * ((miDigits > 2) ? miDigits - 1 : 1);
	mcShapes.AddRectangle(0, -1, iRight, iHeight, true, true);
	for (i = 0; i < miDigits; i++)
	{
		AddDigitPorts(i, (i == 0) ? 0 : iRight, (i == 0) ? 0 : (i - 1) * (int32)(NumSegments() + 1), i == 0);
	}
	muiFirstSegment = mcShapes.NumShapes();
	for (i = 0; i < miDigits; i++)
	{
		AddDigitShapes(2 + SEGMENT_DIGIT_WIDTH * (i + 0.5), (iHeight - 1) / 2.0);
	}
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The digit's segments' ports down one side, then its common one's.
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::AddDigitPorts(int32 iDigit, int32 x, int32 y, bool bLeft)
{
	CChars		szName;
	const char*	szPort;
	size		i;

	for (i = 0; i <= NumSegments(); i++)
	{
		szPort = (i < NumSegments()) ? CSegmentDisplayPins::GetSegmentName(NumSegments(), i) : SEGMENT_DISPLAY_PIN_COMMON;
		szName.Init();
		if (miDigits > 1)
		{
			szName.Append(iDigit + 1);
		}
		szName.Append(szPort);
		AddPortView(szName.Text(), x, y + (int32)i)->SetText(szPort);
		mcShapes.AddText(bLeft ? x + 0.4 : x - 0.4, y + (int32)i, szPort, CF_SansSerif, SEGMENT_PORT_FONT_SIZE, bLeft ? TA_Left : TA_Right);
		szName.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::AddDigitShapes(float64 x, float64 y)
{
	SSegmentLine*	psLine;
	size			i;

	for (i = 0; i < NumSegments(); i++)
	{
		psLine = mbFourteen ? &gasFourteenSegmentLines[i] : &gasSevenSegmentLines[i];
		mcShapes.AddLine(x + psLine->x0, y + psLine->y0, x + psLine->x1, y + psLine->y1, SEGMENT_LINE_WIDTH);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The segments lit in the painter's simulation in the colour of light, the first
// digit's the highest bits (see CSegmentDisplay::GetLit).
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::Paint(CCircuitPainter* pcPainter)
{
	CCircuitComponent*	pcComponent;
	uint64				uiLit;
	bool				bLit;
	size				uiShape;
	size				i;
	size				j;
	ARGB32				sLit;

	sLit = Set32BitColour((uint8)0xE0, (uint8)0x30, (uint8)0x20);
	pcComponent = (pcPainter->GetCircuitSimulation() != NULL) ? GetComponent(pcPainter) : NULL;
	uiLit = (pcComponent != NULL) ? GetPanel(pcComponent, pcPainter->GetTime()) : 0;
	for (i = 0; i < (size)miDigits; i++)
	{
		for (j = 0; j < NumSegments(); j++)
		{
			uiShape = muiFirstSegment + i * NumSegments() + j;
			bLit = ((uiLit >> ((miDigits - 1 - i) * NumSegments() + j)) & 1) != 0;
			mcShapes.SetBorder(uiShape, bLit ? SC_Explicit : SC_HiddenText, sLit);
		}
	}
	CUnpoweredView::Paint(pcPainter);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CUnpoweredView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("digits", miDigits);
	pcWriter->Attribute("fourteenSegments", mbFourteen);
	pcWriter->Attribute("commonAnode", mbCommonAnode);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: reads the placement and makes the view as every view does, but what it reads and checks is its own.
bool CSegmentDisplayView::LoadXML(CMarkupTag* pcTag)
{
	int32		x;
	int32		y;
	ERotation	eRotation;
	char*		szName;
	int32		iDigits;
	bool		bFourteen;
	bool		bCommonAnode;

	if (!LoadXMLPlacement(pcTag, &x, &y, &eRotation, &szName))
	{
		return false;
	}
	if (!pcTag->GetInt32Attribute("digits", &iDigits) || (iDigits < 1) || (iDigits > SEGMENT_DISPLAY_MAX_DIGITS) || !pcTag->GetBoolAttribute("fourteenSegments", &bFourteen) || !pcTag->GetBoolAttribute("commonAnode", &bCommonAnode))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs from 1 to 4 digits, and whether it has fourteenSegments and a commonAnode.", NULL);
	}
	Init(x, y, eRotation, szName, iDigits, bFourteen, bCommonAnode);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CSegmentDisplayView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	return &OTMalloc<CSegmentDisplay>(pcSimulation, mszName.Text(), OTMalloc<CSegmentDisplayPins>((size)miDigits, NumSegments()), mbCommonAnode);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CSegmentDisplayView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	pcProperties->AddInteger("digits", miDigits, 1, SEGMENT_DISPLAY_MAX_DIGITS);
	pcProperties->AddBoolean("fourteenSegments", mbFourteen);
	pcProperties->AddBoolean("commonAnode", mbCommonAnode);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CSegmentDisplayView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, "DS");
	Init(x, y, eRotation, szName.Text(), 1, false, false);
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CSegmentDisplayView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	Init(x, y, eRotation, pcProperties->GetText("name", ""), (int32)pcProperties->GetInteger("digits", miDigits), pcProperties->GetBoolean("fourteenSegments", mbFourteen), pcProperties->GetBoolean("commonAnode", mbCommonAnode));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CSegmentDisplayView::GetType(void) { return SEGMENT_DISPLAY_TYPE; }
const char* CSegmentDisplayView::GetXMLName(void) const { return "SegmentDisplay"; }
size CSegmentDisplayView::NumSegments(void) const { return mbFourteen ? SEGMENT_DISPLAY_FOURTEEN : SEGMENT_DISPLAY_SEVEN; }
size CSegmentDisplayView::NumPanelBits(void) { return (size)miDigits * NumSegments(); }
uint64 CSegmentDisplayView::GetPanel(CCircuitComponent* pcComponent, int64 iTime) { return ((CSegmentDisplay*)pcComponent)->GetLit(iTime); }

