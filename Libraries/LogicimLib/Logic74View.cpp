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
#include "MicroprocessorLib/AndGate.h"
#include "MicroprocessorLib/OrGate.h"
#include "MicroprocessorLib/XorGate.h"
#include "MicroprocessorLib/Buffer.h"
#include "MicroprocessorLib/DTypeFlipFlop.h"
#include "AndGateView.h"
#include "OrGateView.h"
#include "BufferView.h"
#include "ComponentPlacement.h"
#include "Logic74View.h"


//The box's edges, the ports either side of it and the room above and below its gates for its titles.
#define LOGIC_74_LEFT				-4
#define LOGIC_74_RIGHT				5
#define LOGIC_74_INPUT_X			-5
#define LOGIC_74_OUTPUT_X			6
#define LOGIC_74_MARGIN				2.5


//////////////////////////////////////////////////////////////////////////
//
// What a 74 series package and unit are both saved with: their placement,
// family, part type and pin spacing (1 when it isn't written).
//
//////////////////////////////////////////////////////////////////////////
static bool LoadLogic74XML(CMarkupTag* pcTag, SLogic74XML* psPart)
{
	if (!CIntegratedCircuitView::LoadIntegratedCircuitXML(pcTag, &psPart->sIntegratedCircuit))
	{
		return false;
	}
	psPart->szPartType = pcTag->GetStringAttribute("partType");
	if (StrEmpty(psPart->szPartType))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a partType attribute.", NULL);
	}
	if (!pcTag->GetInt32Attribute("pinSpacing", &psPart->iPinSpacing))
	{
		psPart->iPinSpacing = 1;
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Half the height of a gate as its view draws it: a buffer's triangle or
// a gate's body.
//
//////////////////////////////////////////////////////////////////////////
static float64 GetLogic74GateHalfHeight(EGateFunction eFunction, int iInputCount, int iPinSpacing)
{
	if (CGateArray::IsSingleInput(eFunction))
	{
		return 0.75;
	}
	return CLogicGateView::CalculateWidth(CLogicGateView::GetBodyInputCount(iInputCount, iPinSpacing));
}


//////////////////////////////////////////////////////////////////////////
//
// Where a gate's inputs are, from its position: a grid unit back, or two
// for an exclusive OR.
//
//////////////////////////////////////////////////////////////////////////
static int32 GetLogic74GateInputX(EGateFunction eFunction)
{
	if ((eFunction == GF_Xor) || (eFunction == GF_Xnor))
	{
		return -2;
	}
	return -1;
}


//////////////////////////////////////////////////////////////////////////
//
// Where a gate's output is, from its position, before any bubble.
//
//////////////////////////////////////////////////////////////////////////
static int32 GetLogic74GateOutputX(EGateFunction eFunction)
{
	if (CGateArray::IsSingleInput(eFunction))
	{
		return 1;
	}
	return 2;
}


//////////////////////////////////////////////////////////////////////////
//
// The gate's body (not its ports) with its position at (x, y).
//
//////////////////////////////////////////////////////////////////////////
static void AddLogic74GateBody(CComponentShapes* pcShapes, EGateFunction eFunction, float64 x, float64 y, int iInputCount)
{
	switch (eFunction)
	{
	case GF_And:
	case GF_Nand:
		CAndGateView::AddAndShapes(pcShapes, x, y, iInputCount);
		break;
	case GF_Or:
	case GF_Nor:
		COrGateView::AddOrShapes(pcShapes, x, y, iInputCount, false);
		break;
	case GF_Xor:
	case GF_Xnor:
		COrGateView::AddOrShapes(pcShapes, x, y, iInputCount, true);
		break;
	case GF_Buffer:
	case GF_Inverter:
		CBufferView::AddBufferShape(pcShapes, x, y, 0.75);
		break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A part type with no row is kept, so it's saved as it was, but draws an
// empty box.  A pin layout that isn't one of the part's pins (the part
// type was changed, say, or one of single pins for buses) is dropped.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szPartType, SLogic74PackageLayout* psLayout)
{
	SLogic74PackageLayout	sPlaced;

	if (psLayout == NULL)
	{
		sPlaced.Init();
		psLayout = &sPlaced;
	}
	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	mszPartType.Init(szPartType);
	FindLogic74Part(&msType, szPartType);
	mszPinLayout.Init();

	CLogicBlockView::GetDefaultParams(LBK_Register, &msParams);
	msParams.iPinSpacing = 1;
	meKind = LBK_Register;

	if (msType.psPart == NULL)
	{
		mcShapes.AddRectangle(LOGIC_74_LEFT, -LOGIC_74_MARGIN, LOGIC_74_RIGHT, LOGIC_74_MARGIN, true, true);
		CreateTitles(-LOGIC_74_MARGIN, LOGIC_74_MARGIN);
	}
	else if (msType.psPart->eKind == L74K_Block)
	{
		meKind = msType.psPart->eBlock;
		msParams = msType.psPart->sParams;
		msParams.iPinSpacing = psLayout->iPinSpacing;
		msParams.Set(LBF_Buses, msType.psPart->sParams.Has(LBF_Buses) && !psLayout->bSinglePins);
		if (meKind == LBK_FlipFlops)
		{
			msParams.iGroups = msType.iUnitCount;  //One of a 74LVC1G74.
		}
		ClampParams(meKind, &msParams);
		if (!StrEmpty(psLayout->szPinLayout))
		{
			mszPinLayout.Set(psLayout->szPinLayout);
		}
		CreatePartBlock();
	}
	else
	{
		msParams.iPinSpacing = psLayout->iPinSpacing;
		ClampParams(meKind, &msParams);
		CreateGates();
	}
	CreatePowerPortViews();
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::Kill(void)
{
	mszPinLayout.Kill();
	mszPartType.Kill();
	CLogicBlockView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// How far apart the gates are, so each gate's inputs (and its bubble) are
// clear of the next's: two grid units for buffers.  It's even, so with a
// pin spacing of two every gate's inputs are on the same two unit grid.
//
//////////////////////////////////////////////////////////////////////////
int32 CLogic74PackageView::GetGatePitch(int iInputCount, int iPinSpacing)
{
	if (iInputCount <= 1)
	{
		return 2;
	}
	return 2 * (int32)CLogicGateView::CalculateWidth(CLogicGateView::GetBodyInputCount(iInputCount, iPinSpacing)) + 2;
}


//////////////////////////////////////////////////////////////////////////
//
// The gates one above the other about the position, the first at the top,
// all the inputs' ports and then all the outputs'.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::CreateGates(void)
{
	SLogic74Part*	psPart;
	int				iUnitCount;
	int32			iPitch;
	int32			iFirst;
	int				i;
	size			j;
	CArrayInt		aiOffsets;
	CChars			szName;
	float64			fHalfHeight;
	float64			fTop;
	float64			fBottom;

	psPart = msType.psPart;
	iUnitCount = msType.iUnitCount;
	iPitch = GetGatePitch(psPart->iInputCount, msParams.iPinSpacing);
	iFirst = -((iUnitCount - 1) * iPitch) / 2;
	if (msParams.iPinSpacing > 1)
	{
		//On the pins' grid.
		iFirst -= iFirst % 2;
	}
	fHalfHeight = CGateArray::IsSingleInput(psPart->eGateFunction) ? 0.5 : CLogicGateView::CalculateWidth(CLogicGateView::GetBodyInputCount(psPart->iInputCount, msParams.iPinSpacing));
	fTop = iFirst - fHalfHeight - LOGIC_74_MARGIN;
	fBottom = iFirst + (iUnitCount - 1) * iPitch + fHalfHeight + LOGIC_74_MARGIN;

	mcShapes.AddRectangle(LOGIC_74_LEFT, fTop, LOGIC_74_RIGHT, fBottom, true, true);
	for (i = 0; i < iUnitCount; i++)
	{
		AddGateShapes(psPart->eGateFunction, iFirst + i * iPitch, psPart->iInputCount, LOGIC_74_INPUT_X, LOGIC_74_OUTPUT_X);
	}

	aiOffsets.Init();
	CLogicGateView::CalculatePortOffsets(&aiOffsets, psPart->iInputCount, msParams.iPinSpacing);
	for (i = 0; i < iUnitCount; i++)
	{
		for (j = 0; j < aiOffsets.NumElements(); j++)
		{
			szName.Init();
			CGateArrayPins::GetInputName(&szName, i, j);
			AddPortView(szName.Text(), LOGIC_74_INPUT_X, iFirst + i * iPitch + aiOffsets.GetValue(j));
			szName.Kill();
		}
	}
	aiOffsets.Kill();
	for (i = 0; i < iUnitCount; i++)
	{
		szName.Init();
		CGateArrayPins::GetOutputName(&szName, i);
		AddPortView(szName.Text(), LOGIC_74_OUTPUT_X, iFirst + i * iPitch);
		szName.Kill();
	}

	CreateTitles(fTop, fBottom);
}


//////////////////////////////////////////////////////////////////////////
//
// A gate at y with lines from its inputs back to iInputX and from its
// output (or its bubble) on to iOutputX.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::AddGateShapes(EGateFunction eFunction, float64 y, int iInputCount, int32 iInputX, int32 iOutputX)
{
	CArrayInt	aiOffsets;
	size		i;
	float64		fOutputX;

	AddLogic74GateBody(&mcShapes, eFunction, 0, y, CLogicGateView::GetBodyInputCount(iInputCount, msParams.iPinSpacing));

	aiOffsets.Init();
	CLogicGateView::CalculatePortOffsets(&aiOffsets, iInputCount, msParams.iPinSpacing);
	for (i = 0; i < aiOffsets.NumElements(); i++)
	{
		mcShapes.AddLine(iInputX, y + aiOffsets.GetValue(i), GetLogic74GateInputX(eFunction), y + aiOffsets.GetValue(i));
	}
	aiOffsets.Kill();

	fOutputX = GetLogic74GateOutputX(eFunction);
	if (CGateArray::IsNegated(eFunction))
	{
		mcShapes.AddCircle(fOutputX + 0.5, y, PORT_BUBBLE_DIAMETER / 2, false, true);
		fOutputX += 0.5 + PORT_BUBBLE_DIAMETER / 2;
	}
	mcShapes.AddLine(fOutputX, y, iOutputX, y);
}


//////////////////////////////////////////////////////////////////////////
//
// The pins of the part's kind, labelled as the part's are (see
// SLogic74Part's szPinLabels).
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::GetBlockPins(CArrayLogicBlockPin* pasPins)
{
	CChars			szLabels;
	CArrayChars		aszLabels;
	CChars*			pszLabel;
	size			i;
	size			j;
	size			uiEquals;
	SLogicBlockPin*	psPin;

	CLogicBlockView::GetBlockPins(pasPins);
	if (StrEmpty(msType.psPart->szPinLabels))
	{
		return;
	}
	szLabels.Init(msType.psPart->szPinLabels);
	aszLabels.Init();
	szLabels.Split(&aszLabels, ',');
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		psPin = pasPins->Get(i);
		for (j = 0; j < aszLabels.NumElements(); j++)
		{
			pszLabel = aszLabels.Get(j);
			uiEquals = pszLabel->Find('=');
			if ((StrLen(psPin->szPortName) == uiEquals) && (strncmp(psPin->szPortName, pszLabel->Text(), uiEquals) == 0))
			{
				StrCpySafe(psPin->szLabel, pszLabel->Text(uiEquals + 1), LOGIC_BLOCK_NAME_LENGTH);
			}
		}
	}
	aszLabels.Kill();
	szLabels.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The block of the part's generic chip with its description at the top
// and its part number at the bottom.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::CreatePartBlock(void)
{
	CChars	szDescription;
	CChars	szPartNumber;

	szDescription.Init();
	GetDescription(&szDescription);
	szPartNumber.Init();
	GetPartNumber(&szPartNumber);
	if (!CreateBlock(szDescription.Text(), szPartNumber.Text(), mszPinLayout.Text()))
	{
		mszPinLayout.Set("");
	}
	szPartNumber.Kill();
	szDescription.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The description inside the top of the box and the part number inside
// its bottom.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::CreateTitles(float64 fTop, float64 fBottom)
{
	CChars	sz;
	float64	fMiddle;

	fMiddle = (LOGIC_74_LEFT + LOGIC_74_RIGHT) / 2.0;
	if (msType.psPart != NULL)
	{
		sz.Init();
		GetDescription(&sz);
		mcShapes.AddText(fMiddle, fTop + 1.2, sz.Text(), CF_SansSerif, LOGIC_74_FONT_SIZE, TA_Centre);
		sz.Kill();
	}
	sz.Init();
	GetPartNumber(&sz);
	mcShapes.AddText(fMiddle, fBottom - 1.2, sz.Text(), CF_SansSerifBold, LOGIC_74_FONT_SIZE, TA_Centre);
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CLogic74PackageView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	SLogic74Part*	psPart;

	psPart = msType.psPart;
	if (psPart == NULL)
	{
		gcLogger.Error2(__METHOD__, " There is no 74 series part [", mszPartType.Text(), "] to simulate [", mszName.Text(), "].", NULL);
		return NULL;
	}
	if (psPart->eKind == L74K_Block)
	{
		return CreateChip(meKind, &msParams, pcSimulation, mszName.Text(), pcFamily);
	}
	return &OTMalloc<CGateArray>(pcSimulation, mszName.Text(), OTMalloc<CGateArrayPins>(msType.iUnitCount, psPart->iInputCount, pcFamily), psPart->eGateFunction);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::GetPartNumber(CChars* psz)
{
	GetLogic74PartNumber(psz, mszFamily.Text(), mszPartType.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::GetDescription(CChars* psz)
{
	if (msType.psPart != NULL)
	{
		GetLogic74Description(psz, &msType);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Its part number, "74HC00".
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::AppendPartName(CChars* pszDest)
{
	GetLogic74PartNumber(pszDest, GetFamily(), mszPartType.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74PackageView::GetType(void)
{
	return "74 Series Package";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74PackageView::GetXMLName(void) const
{
	return "Logic74Package";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("partType", mszPartType.Text());
	if (msParams.iPinSpacing > 1)
	{
		pcWriter->Attribute("pinSpacing", (int32)msParams.iPinSpacing);
	}
	if (IsBlockWithBuses() && msParams.Has(LBF_Buses))
	{
		pcWriter->Attribute("singlePins", false);
	}
	if (!mszPinLayout.Empty())
	{
		pcWriter->Attribute("pinLayout", mszPinLayout.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// One saved before a part had buses has no singlePins, and has them single.
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74PackageView::LoadXML(CMarkupTag* pcTag)
{
	SLogic74XML				sPart;
	SLogic74PackageLayout	sLayout;

	if (!LoadLogic74XML(pcTag, &sPart))
	{
		return false;
	}
	sLayout.iPinSpacing = sPart.iPinSpacing;
	sLayout.szPinLayout = pcTag->GetStringAttribute("pinLayout");
	if (!pcTag->GetBoolAttribute("singlePins", &sLayout.bSinglePins))
	{
		sLayout.bSinglePins = true;
	}
	Init(sPart.sIntegratedCircuit.x, sPart.sIntegratedCircuit.y, sPart.sIntegratedCircuit.eRotation, sPart.sIntegratedCircuit.szName, sPart.sIntegratedCircuit.szFamily, sPart.sIntegratedCircuit.bExplicitPowerPorts, sPart.szPartType, &sLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its part's type ("00") after its name and power.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74PackageView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	pcProperties->AddText("partType", mszPartType.Text());
	pcProperties->AddInteger("pinSpacing", (msParams.iPinSpacing >= 1) ? msParams.iPinSpacing : 1, 1, LOGIC_BLOCK_MAX_PIN_SPACING);
	if (IsBlockWithBuses())
	{
		pcProperties->AddBoolean("singlePins", HasSinglePins());
	}
	if (!mszPinLayout.Empty())
	{
		pcProperties->AddText("pinLayout", mszPinLayout.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Not placed on its own: it's placed with its part type (see
// NewPlacedComponentView).
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74PackageView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74PackageView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SLogic74PackageLayout	sLayout;

	sLayout.iPinSpacing = (int)pcProperties->GetInteger("pinSpacing", msParams.iPinSpacing);
	sLayout.szPinLayout = pcProperties->GetText("pinLayout", "");
	sLayout.bSinglePins = pcProperties->GetBoolean("singlePins", false);
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("family", ""), pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts), pcProperties->GetText("partType", ""), &sLayout);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74PackageView::GetPartType(void) const { return mszPartType.Text(); }
SLogic74Part* CLogic74PackageView::GetPart(void) const { return msType.psPart; }
int CLogic74PackageView::GetUnitCount(void) const { return msType.iUnitCount; }
const char* CLogic74PackageView::GetPinLayout(void) const { return mszPinLayout.Text(); }
bool CLogic74PackageView::IsBlockWithBuses(void) const { return (msType.psPart != NULL) && (msType.psPart->eKind == L74K_Block) && msType.psPart->sParams.Has(LBF_Buses); }
bool CLogic74PackageView::HasSinglePins(void) const { return IsBlockWithBuses() && !msParams.Has(LBF_Buses); }


//////////////////////////////////////////////////////////////////////////
//
// Whether the part's units are flip flops (a 74LVC74's), not gates.
//
//////////////////////////////////////////////////////////////////////////
static bool IsLogic74FlipFlopPart(SLogic74PartType* psType)
{
	return (psType->psPart != NULL) && (psType->psPart->eKind == L74K_Block) && (psType->psPart->eBlock == LBK_FlipFlops);
}


//////////////////////////////////////////////////////////////////////////
//
// iUnit is from 0 (Unit A).  A unit of a part type there's no row for is
// drawn as a buffer and can't be simulated.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, const char* szPartType, int iUnit, int iPinSpacing)
{
	EGateFunction	eFunction;
	int				iInputCount;

	FindLogic74Part(&msType, szPartType);
	eFunction = ((msType.psPart != NULL) && (msType.psPart->eKind == L74K_Gates)) ? msType.psPart->eGateFunction : GF_Buffer;
	iInputCount = ((msType.psPart != NULL) && (msType.psPart->eKind == L74K_Gates)) ? msType.psPart->iInputCount : 1;

	CLogicGateView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts, iInputCount, 1, CGateArray::IsNegated(eFunction));
	SetPinSpacing(iPinSpacing);
	mszPartType.Init(szPartType);
	if ((iUnit < 0) || (iUnit >= LOGIC_74_MAX_UNITS))
	{
		iUnit = 0;
	}
	miUnit = iUnit;

	if (IsLogic74FlipFlopPart(&msType))
	{
		CreateFlipFlop();
	}
	else
	{
		CreateGate();
	}
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
// The flip flop as the generic D flip flop view draws it, with its unit
// above and its family below.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::CreateFlipFlop(void)
{
	SPortViewCreator	asLeft[] = {	{ "CP", "CP",	1, true,  false },
										{ "SD", "SD",	1, false, true },
										{ "D",	"D",	1, false, false },
										{ "RD", "RD",	1, false, true } };
	SPortViewCreator	asRight[] = {	{ "Q",	"Q",	1, false, false },
										{ "Q",	"QB",	1, false, true } };
	CChars				szUnit;

	mcShapes.AddRectangle(-3, -4, 3, 4, true, true);
	CreatePowerPortViews();
	CreateLabelledPortViews(asLeft, 4, asRight, 2, -3, 3, -3, -1, 2);

	szUnit.Init("Unit ");
	szUnit.Append(GetUnitLetter());
	mcShapes.AddText(0, -4.75, szUnit.Text(), CF_SansSerif, LOGIC_74_UNIT_FONT_SIZE, TA_Centre);
	szUnit.Kill();
	mcShapes.AddText(0, 4.75, mszFamily.Text(), CF_SansSerif, LOGIC_74_UNIT_FONT_SIZE, TA_Centre);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::Kill(void)
{
	mszPartType.Kill();
	CLogicGateView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The gate as the generic gate view draws it, with its unit above and its
// family below.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::CreateGate(void)
{
	EGateFunction	eFunction;
	float64			fHalfHeight;
	CChars			szUnit;

	eFunction = ((msType.psPart != NULL) && (msType.psPart->eKind == L74K_Gates)) ? msType.psPart->eGateFunction : GF_Buffer;
	AddLogic74GateBody(&mcShapes, eFunction, 0, 0, CLogicGateView::GetBodyInputCount(miInputCount, miPinSpacing));
	if (CGateArray::IsSingleInput(eFunction))
	{
		CreateBufferPortViews();
	}
	else
	{
		CreateGatePortViews(-1 - GetLogic74GateInputX(eFunction));
	}

	fHalfHeight = GetLogic74GateHalfHeight(eFunction, miInputCount, miPinSpacing) + 0.75;
	szUnit.Init("Unit ");
	szUnit.Append(GetUnitLetter());
	mcShapes.AddText(0.5, -fHalfHeight, szUnit.Text(), CF_SansSerif, LOGIC_74_UNIT_FONT_SIZE, TA_Centre);
	szUnit.Kill();
	mcShapes.AddText(0.5, fHalfHeight, mszFamily.Text(), CF_SansSerif, LOGIC_74_UNIT_FONT_SIZE, TA_Centre);
}


//////////////////////////////////////////////////////////////////////////
//
// A buffer is only as wide as its triangle.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::IncludeExtraBounds(SFloat64Bounds* psBounds)
{
	if ((msType.psPart == NULL) || (msType.psPart->eKind != L74K_Gates) || CGateArray::IsSingleInput(msType.psPart->eGateFunction))
	{
		return;
	}
	CLogicGateView::IncludeExtraBounds(psBounds);
}


//////////////////////////////////////////////////////////////////////////
//
// The generic single gate of the unit's function.
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CLogic74UnitView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	if (msType.psPart == NULL)
	{
		gcLogger.Error2(__METHOD__, " There is no 74 series part [", mszPartType.Text(), "] to simulate [", mszName.Text(), "].", NULL);
		return NULL;
	}
	if (IsLogic74FlipFlopPart(&msType))
	{
		return &OTMalloc<CDTypeFlipFlop>(pcSimulation, mszName.Text(), OTMalloc<CDTypeFlipFlopPins>(pcFamily));
	}
	if (msType.psPart->eKind != L74K_Gates)
	{
		gcLogger.Error2(__METHOD__, " 74 series part [", mszPartType.Text(), "] has no units to simulate [", mszName.Text(), "].", NULL);
		return NULL;
	}

	switch (msType.psPart->eGateFunction)
	{
	case GF_And:
		return &OTMalloc<CAndGate>(pcSimulation, mszName.Text(), OTMalloc<CAndGatePins>(miInputCount, pcFamily));
	case GF_Nand:
		return &OTMalloc<CNandGate>(pcSimulation, mszName.Text(), OTMalloc<CAndGatePins>(miInputCount, pcFamily));
	case GF_Or:
		return &OTMalloc<COrGate>(pcSimulation, mszName.Text(), OTMalloc<COrGatePins>(miInputCount, pcFamily));
	case GF_Nor:
		return &OTMalloc<CNorGate>(pcSimulation, mszName.Text(), OTMalloc<COrGatePins>(miInputCount, pcFamily));
	case GF_Xor:
		return &OTMalloc<CXorGate>(pcSimulation, mszName.Text(), OTMalloc<CXorGatePins>(miInputCount, pcFamily));
	case GF_Xnor:
		return &OTMalloc<CXnorGate>(pcSimulation, mszName.Text(), OTMalloc<CXorGatePins>(miInputCount, pcFamily));
	case GF_Inverter:
		return &OTMalloc<CInverter>(pcSimulation, mszName.Text(), OTMalloc<CBufferPins>(1, pcFamily));
	default:
		return &OTMalloc<CBuffer>(pcSimulation, mszName.Text(), OTMalloc<CBufferPins>(1, pcFamily));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The part's next unit where this one is, named, turned, mirrored and of
// the family as it is.  NULL after the part's last unit.
//
//////////////////////////////////////////////////////////////////////////
CComponentView* CLogic74UnitView::NewNextUnit(void)
{
	CLogic74UnitView*	pcNext;

	if (miUnit + 1 >= GetUnitCount())
	{
		return NULL;
	}
	pcNext = NewMalloc<CLogic74UnitView>();
	pcNext->Init(msPosition.x, msPosition.y, meRotation, mszName.Text(), mszFamily.Text(), mbExplicitPowerPorts, mszPartType.Text(), miUnit + 1, miPinSpacing);
	pcNext->SetMirrored(mbMirrored);
	pcNext->SetImpliedVcc(mfImpliedVcc);
	pcNext->SetPowerRails(mszVccRail.Text(), mszGndRail.Text());
	return pcNext;
}


//////////////////////////////////////////////////////////////////////////
//
// Its part number, "74HC00".
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::AppendPartName(CChars* pszDest)
{
	GetLogic74PartNumber(pszDest, GetFamily(), mszPartType.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74UnitView::GetType(void)
{
	return "74 Series Unit";
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74UnitView::GetXMLName(void) const
{
	return "Logic74Unit";
}


//////////////////////////////////////////////////////////////////////////
//
// As an integrated circuit's, with the part's type and the unit's letter.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CChars	szUnit;

	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("partType", mszPartType.Text());
	szUnit.Init();
	szUnit.Append(GetUnitLetter());
	pcWriter->Attribute("unit", szUnit.Text());
	szUnit.Kill();
	if (miPinSpacing > 1)
	{
		pcWriter->Attribute("pinSpacing", (int32)miPinSpacing);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74UnitView::LoadXML(CMarkupTag* pcTag)
{
	SLogic74XML	sPart;
	char*		szUnit;

	if (!LoadLogic74XML(pcTag, &sPart))
	{
		return false;
	}
	szUnit = pcTag->GetStringAttribute("unit");
	if ((szUnit == NULL) || (szUnit[0] < 'A') || (szUnit[0] >= 'A' + LOGIC_74_MAX_UNITS) || (szUnit[1] != '\0'))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a unit letter.", NULL);
	}
	Init(sPart.sIntegratedCircuit.x, sPart.sIntegratedCircuit.y, sPart.sIntegratedCircuit.eRotation, sPart.sIntegratedCircuit.szName, sPart.sIntegratedCircuit.szFamily, sPart.sIntegratedCircuit.bExplicitPowerPorts, sPart.szPartType, szUnit[0] - 'A', sPart.iPinSpacing);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its part's type and which of the part's units it is, after its name and
// power.
//
//////////////////////////////////////////////////////////////////////////
void CLogic74UnitView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	const char*		aszUnits[LOGIC_74_MAX_UNITS] = { "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z" };
	int				iUnitCount;

	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	pcProperties->AddText("partType", mszPartType.Text());
	iUnitCount = GetUnitCount();
	if (iUnitCount <= miUnit)
	{
		iUnitCount = miUnit + 1;
	}
	pcProperties->AddChoice("unit", aszUnits, (size)iUnitCount, (size)miUnit);
	pcProperties->AddInteger("pinSpacing", miPinSpacing, 1, LOGIC_GATE_MAX_PIN_SPACING);
}


//////////////////////////////////////////////////////////////////////////
//
// Not placed on its own: it's placed with its part type (see
// NewPlacedComponentView).
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74UnitView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogic74UnitView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("family", ""), pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts), pcProperties->GetText("partType", ""), (int)pcProperties->GetChoice("unit", (size)miUnit), (int)pcProperties->GetInteger("pinSpacing", miPinSpacing));
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogic74UnitView::GetPartType(void) const { return mszPartType.Text(); }
SLogic74Part* CLogic74UnitView::GetPart(void) const { return msType.psPart; }
int CLogic74UnitView::GetUnit(void) const { return miUnit; }
char CLogic74UnitView::GetUnitLetter(void) const { return (char)('A' + miUnit); }
int CLogic74UnitView::GetUnitCount(void) const { return (msType.psPart != NULL) ? msType.iUnitCount : 1; }

