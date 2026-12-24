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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/PointerFunctions.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "LogicimLib/AndGateView.h"
#include "LogicimLib/OrGateView.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/MemoryView.h"
#include "LogicimLib/LTC6903View.h"
#include "LogicimLib/PeripheralView.h"
#include "LogicimLib/ProgrammableLogicView.h"
#include "LogicimLib/SDCardView.h"
#include "LogicimLib/W65C816View.h"
#include "LogicimLib/FlipFlopView.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/TunnelView.h"
#include "LogicimLib/CircuitTextMarkupParser.h"
#include "LogicimLib/SplitterView.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "LogicimLib/TraceAutoConnector.h"
#include "LogicimLib/ComponentShapes.h"
#include "KicadSchemLogicimConverter.h"
#include "KicadSchemBoards.h"
#include "KicadSchemLogicimConverterInternal.h"
#include "KicadSchemLogicPins.h"
#include "KicadSchemSupplyNames.h"


//////////////////////////////////////////////////////////////////////////
//
// A gate (or buffer) of one bit inputs at the origin, with implied power.
//
//////////////////////////////////////////////////////////////////////////
template<class M>
static CComponentView* NewKicadSchemGateView(ERotation eRotation, const char* szName, const char* szFamily, int iInputCount)
{
	M*	pcGate;

	pcGate = NewMalloc<M>();
	pcGate->Init(0, 0, eRotation, szName, szFamily, false, iInputCount, 1);
	return pcGate;
}


//////////////////////////////////////////////////////////////////////////
//
// A gate of one bit inputs at the origin, with implied power, its inputs
// KICAD_SCHEM_LOGICIM_PIN_SPACING apart.
//
//////////////////////////////////////////////////////////////////////////
template<class M>
static CComponentView* NewKicadSchemSpacedGateView(ERotation eRotation, const char* szName, const char* szFamily, int iInputCount)
{
	M*	pcGate;

	pcGate = NewMalloc<M>();
	pcGate->Init(0, 0, eRotation, szName, szFamily, false, iInputCount, 1, KICAD_SCHEM_LOGICIM_PIN_SPACING);
	return pcGate;
}


//////////////////////////////////////////////////////////////////////////
//
// The symbol's part, not parsed yet.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPart::Init(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	this->pcSymbol = pcSymbol;
	this->pcLibSymbol = pcLibSymbol;
	eFunction = KSLF_None;
	bUnknownFamily = false;
	szFamily.Init();
	szUnknownFamily.Init();
	szPartType.Init();
	psMemory = NULL;
	eChip = LBK_NumKinds;
	szContents.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPart::Kill(void)
{
	szContents.Kill();
	szPartType.Kill();
	szUnknownFamily.Kill();
	szFamily.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the library symbol's name, or else the symbol's value, is a
// real 74 series part ("74LVC74"), its family and part type kept.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemLogicPart::Parse74Part(void)
{
	szFamily.Clear();
	szPartType.Clear();
	eFunction = KSLF_None;
	if (!ParseKicadSchemLogic74Part(pcLibSymbol->GetName(), &szFamily, &szPartType) && !ParseKicadSchemLogic74Part(pcSymbol->GetValue(), &szFamily, &szPartType))
	{
		return false;
	}
	UseKnownFamily();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the library symbol's name, or else the symbol's value, is a
// logic function's part ("74HC00", "SN74LVC1G08"), its function, family
// and part type kept.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemLogicPart::ParseFunction(void)
{
	szFamily.Clear();
	szPartType.Clear();
	eFunction = ParseKicadSchemLogicFunction(pcLibSymbol->GetName(), &szFamily, &szPartType);
	if (eFunction == KSLF_None)
	{
		eFunction = ParseKicadSchemLogicFunction(pcSymbol->GetValue(), &szFamily, &szPartType);
	}
	if (eFunction == KSLF_None)
	{
		return false;
	}
	UseKnownFamily();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the symbol's value, or else its library symbol's name, is a
// memory's part number ("SST39VF010-70-4I-NHE"), kept as the part type.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemLogicPart::ParseMemoryPart(void)
{
	const char*	szPartNumber;

	szPartNumber = pcSymbol->GetValue();
	psMemory = FindMemoryPart(szPartNumber);
	if (psMemory == NULL)
	{
		szPartNumber = pcLibSymbol->GetName();
		psMemory = FindMemoryPart(szPartNumber);
	}
	if (psMemory == NULL)
	{
		return false;
	}
	szPartType.Set(szPartNumber);
	szFamily.Set(DEFAULT_FAMILY);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the symbol's value, or else its library symbol's name, is a
// chip's with its own view ("W65C816S6TQG-14"): see GetKicadSchemChipKind.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemLogicPart::ParseChipPart(void)
{
	eChip = GetKicadSchemChipKind(pcSymbol->GetValue());
	if (eChip == LBK_NumKinds)
	{
		eChip = GetKicadSchemChipKind(pcLibSymbol->GetName());
	}
	szFamily.Set(DEFAULT_FAMILY);
	return eChip != LBK_NumKinds;
}


//////////////////////////////////////////////////////////////////////////
//
// A family there are no timings for becomes the default, LVC, and is
// kept as the unknown one.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPart::UseKnownFamily(void)
{
	bUnknownFamily = !IsKicadSchemLogicimFamily(szFamily.Text());
	szUnknownFamily.Clear();
	if (bUnknownFamily)
	{
		szUnknownFamily.Set(&szFamily);
		szFamily.Set(DEFAULT_FAMILY);
	}
}


//Orders a part's pins, by index, by their letters.
struct SKicadSchemLetterOrder
{
	SKicadSchemLogicPins*	psPins;

	bool	IsBefore(size uiPin, size uiOther);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemLetterOrder::IsBefore(size uiPin, size uiOther)
{
	return StringCompare(psPins->GetPin(uiPin)->szLetters.Text(), psPins->GetPin(uiOther)->szLetters.Text()) < 0;
}


//////////////////////////////////////////////////////////////////////////
//
// The layout of the pins of gate number uiGroup (all the pins if
// ARRAY_ELEMENT_NOT_FOUND): the
// inputs in letter order, the output (a gate's Y, a flip flop's Q) and
// the centres of all of them, of the inputs and of the outputs.  The
// layout's inputs must be killed.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemLogicLayout(SKicadSchemLogicPins* psPins, size uiGroup, EKicadSchemLogicFunction eFunction, SKicadSchemLogicLayout* psLayout)
{
	size					i;
	SKicadSchemLogicPin*	psPin;
	SKicadSchemPointMean	sCentre;
	SKicadSchemPointMean	sInputs;
	SKicadSchemPointMean	sOutputs;
	SKicadSchemLetterOrder	sOrder;

	sOrder.psPins = psPins;
	psLayout->auiInputs.Init();
	psLayout->uiOutput = ARRAY_ELEMENT_NOT_FOUND;
	sCentre.Init();
	sInputs.Init();
	sOutputs.Init();
	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		if ((uiGroup != ARRAY_ELEMENT_NOT_FOUND) && (psPin->uiGroup != uiGroup))
		{
			continue;
		}
		sCentre.Add(&psPin->sPosition);
		if (IsKicadSchemLogicOutput(psPin, eFunction))
		{
			sOutputs.Add(&psPin->sPosition);
			if ((eFunction != KSLF_DFlipFlop) || (StringCompare(GetKicadSchemFlipFlopPortName(&psPin->szLetters, psPin->bNegated), "Q") == 0))
			{
				psLayout->uiOutput = i;
			}
		}
		else
		{
			psLayout->auiInputs.InsertInOrder(i, &sOrder);
			sInputs.Add(&psPin->sPosition);
		}
	}
	sCentre.Get(&psLayout->sCentre);
	sInputs.Get(&psLayout->sInputs);
	sOutputs.Get(&psLayout->sOutputs);
}


//////////////////////////////////////////////////////////////////////////
//
// The unit's pins (not its power pins), each split into its gate number
// and letters (see SplitKicadSchemLogicPinName), with where it is.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::CollectLogicPins(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins)
{
	size					i;
	CKicadSchemLibPin*		pcPin;
	CChars					szIndex;
	CChars					szLetters;
	bool					bNegated;
	SFloat64Vec2			sPosition;

	for (i = 0; i < psPart->pcLibSymbol->NumPins(); i++)
	{
		pcPin = psPart->pcLibSymbol->GetPin(i);
		if (!psPart->pcSymbol->IsUnitPin(pcPin) || (pcPin->GetType() == KSPT_PowerIn) || IsKicadSchemPowerPinName(pcPin->GetName()))
		{
			continue;
		}
		SplitKicadSchemLogicPinName(pcPin->GetName(), &szIndex, &szLetters, &bNegated);
		mpcFile->GetPinPosition(&sPosition, psPart->pcSymbol, pcPin);
		psPins->AddPin(pcPin, szIndex.Text(), szLetters.Text(), bNegated, &sPosition);
		szLetters.Kill();
		szIndex.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether flip flop number uiGroup's pins are all flip flop ports, among
// them a clock, data and an output.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemFlipFlopValid(SKicadSchemLogicPins* psPins, size uiGroup)
{
	size					i;
	const char*				szPortName;
	bool					bHasCP;
	bool					bHasD;
	bool					bHasQ;
	SKicadSchemLogicPin*	psPin;

	bHasCP = false;
	bHasD = false;
	bHasQ = false;
	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		if (psPin->uiGroup == uiGroup)
		{
			szPortName = GetKicadSchemFlipFlopPortName(&psPin->szLetters, psPin->bNegated);
			if (szPortName == NULL)
			{
				return false;
			}
			bHasCP |= StringCompare(szPortName, "CP") == 0;
			bHasD |= StringCompare(szPortName, "D") == 0;
			bHasQ |= StringCompare(szPortName, "Q") == 0;
		}
	}
	return bHasCP && bHasD && bHasQ;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether gate number uiGroup has an output (Y) and its inputs (one
// letter each): one input for an inverter or buffer, two or more for any
// other gate.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemLogicGateValid(SKicadSchemLogicPins* psPins, size uiGroup, EKicadSchemLogicFunction eFunction)
{
	size					i;
	int						iOutput;
	int						iInputs;
	SKicadSchemLogicPin*	psPin;

	if (eFunction == KSLF_DFlipFlop)
	{
		return IsKicadSchemFlipFlopValid(psPins, uiGroup);
	}

	iOutput = 0;
	iInputs = 0;
	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		if (psPin->uiGroup != uiGroup)
		{
			continue;
		}
		if (psPin->szLetters.Equals("Y"))
		{
			iOutput++;
		}
		else if (psPin->szLetters.Length() == 1)
		{
			iInputs++;
		}
		else
		{
			return false;
		}
	}
	if ((eFunction == KSLF_Inverter) || (eFunction == KSLF_Buffer))
	{
		return (iOutput == 1) && (iInputs == 1);
	}
	return (iOutput == 1) && (iInputs >= 2);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the part has gates and every one is valid (see
// IsKicadSchemLogicGateValid).
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemLogicPartValid(SKicadSchemLogicPins* psPins, EKicadSchemLogicFunction eFunction)
{
	size	uiGroup;

	if (psPins->aszIndices.NumElements() == 0)
	{
		return false;
	}
	for (uiGroup = 0; uiGroup < psPins->aszIndices.NumElements(); uiGroup++)
	{
		if (!IsKicadSchemLogicGateValid(psPins, uiGroup, eFunction))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The name of the part for a gate number: the symbol's reference and the
// gate's letter, as KiCad's U1A (the unit's letter when the gates are
// units).
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemLogicPartName(CChars* pszName, SKicadSchemLogicPart* psPart, CChars* pszIndex)
{
	int		iIndex;

	pszName->Init(psPart->pcSymbol->GetReference());
	if (pszIndex->Length() > 0)
	{
		iIndex = atoi(pszIndex->Text());
		if ((iIndex >= 1) && (iIndex <= 26))
		{
			pszName->Append((char)('A' + iIndex - 1));
		}
		else
		{
			pszName->Append(pszIndex->Text());
		}
	}
	else if (psPart->pcLibSymbol->NumUnits() > 1)
	{
		pszName->Append((char)('A' + psPart->pcSymbol->GetUnit() - 1));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The generic gate (or flip flop) view of the logic function.
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* NewKicadSchemLogicPartView(SKicadSchemLogicPart* psPart, ERotation eRotation, const char* szName, int iInputs)
{
	CDTypeFlipFlopView*		pcFlipFlop;

	switch (psPart->eFunction)
	{
	case KSLF_And:
		return NewKicadSchemSpacedGateView<CAndGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Nand:
		return NewKicadSchemSpacedGateView<CNandGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Or:
		return NewKicadSchemSpacedGateView<COrGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Nor:
		return NewKicadSchemSpacedGateView<CNorGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Xor:
		return NewKicadSchemSpacedGateView<CXorGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Xnor:
		return NewKicadSchemSpacedGateView<CXnorGateView>(eRotation, szName, psPart->szFamily.Text(), iInputs);
	case KSLF_Buffer:
		return NewKicadSchemGateView<CBufferView>(eRotation, szName, psPart->szFamily.Text(), 1);
	case KSLF_Inverter:
		return NewKicadSchemGateView<CInverterView>(eRotation, szName, psPart->szFamily.Text(), 1);
	default:
		pcFlipFlop = NewMalloc<CDTypeFlipFlopView>();
		pcFlipFlop->Init(0, 0, eRotation, szName, psPart->szFamily.Text(), false);
		return pcFlipFlop;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A gate or flip flop for each gate number of the unit's pins.  False
// (and nothing added) if the pins aren't named as a logic part's are.
// A real 74 series gate part is its package, or the unit of it KiCad
// draws (see AddLogic74Part).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogicParts(SKicadSchemLogicPart* psPart)
{
	SKicadSchemLogicPins	sPins;
	size					uiGroup;
	bool					bValid;
	bool					bPackaged;

	sPins.Init();
	CollectLogicPins(psPart, &sPins);
	if (psPart->eFunction != KSLF_DFlipFlop)
	{
		NameUnnamedKicadSchemLogicPins(&sPins);
	}
	bValid = IsKicadSchemLogicPartValid(&sPins, psPart->eFunction);

	bPackaged = false;
	if (bValid && (psPart->eFunction != KSLF_DFlipFlop))
	{
		bPackaged = AddLogic74Part(psPart, &sPins);
	}
	for (uiGroup = 0; bValid && !bPackaged && (uiGroup < sPins.aszIndices.NumElements()); uiGroup++)
	{
		AddLogicPart(psPart, &sPins, uiGroup);
	}
	sPins.Kill();
	return bValid;
}


//////////////////////////////////////////////////////////////////////////
//
// The gate or flip flop for one gate number, facing from its inputs to
// its output, each pin on its port: a gate's inputs' port views come
// first and then the output's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddLogicPart(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins, size uiGroup)
{
	SKicadSchemLogicLayout	sLayout;
	CChars					szName;
	ERotation				eRotation;
	CComponentView*			pcView;
	size					uiItem;
	size					i;
	const char*				szPortName;
	SKicadSchemLogicPin*	psPin;

	GetKicadSchemLogicLayout(psPins, uiGroup, psPart->eFunction, &sLayout);
	eRotation = GetKicadSchemFacing(&sLayout.sInputs, &psPins->GetPin(sLayout.uiOutput)->sPosition);
	GetKicadSchemLogicPartName(&szName, psPart, psPins->aszIndices.Get(uiGroup));
	pcView = NewKicadSchemLogicPartView(psPart, eRotation, szName.Text(), (int)sLayout.auiInputs.NumElements());
	szName.Kill();

	uiItem = mcModel.AddItem(pcView, KSLIK_Part, &sLayout.sCentre, NULL, psPart->pcSymbol);
	if (psPart->eFunction == KSLF_DFlipFlop)
	{
		for (i = 0; i < psPins->NumPins(); i++)
		{
			psPin = psPins->GetPin(i);
			if (psPin->uiGroup == uiGroup)
			{
				szPortName = GetKicadSchemFlipFlopPortName(&psPin->szLetters, psPin->bNegated);
				AddPinTerminal(psPart->pcSymbol, psPin->pcPin, pcView->GetPortView(szPortName), uiItem);
			}
		}
	}
	else
	{
		for (i = 0; i < sLayout.auiInputs.NumElements(); i++)
		{
			AddPinTerminal(psPart->pcSymbol, psPins->GetPin(sLayout.auiInputs.GetValue(i))->pcPin, pcView->GetPortView(i), uiItem);
		}
		AddPinTerminal(psPart->pcSymbol, psPins->GetPin(sLayout.uiOutput)->pcPin, pcView->GetPortView(sLayout.auiInputs.NumElements()), uiItem);
	}
	sLayout.auiInputs.Kill();
	msCounts.uiGates++;
}


//////////////////////////////////////////////////////////////////////////
//
// The generic gate a KiCad logic function is.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemGateFunction(EKicadSchemLogicFunction eFunction, EGateFunction* peGateFunction)
{
	switch (eFunction)
	{
	case KSLF_And:			*peGateFunction = GF_And;		return true;
	case KSLF_Nand:			*peGateFunction = GF_Nand;		return true;
	case KSLF_Or:			*peGateFunction = GF_Or;		return true;
	case KSLF_Nor:			*peGateFunction = GF_Nor;		return true;
	case KSLF_Xor:			*peGateFunction = GF_Xor;		return true;
	case KSLF_Xnor:			*peGateFunction = GF_Xnor;		return true;
	case KSLF_Buffer:		*peGateFunction = GF_Buffer;	return true;
	case KSLF_Inverter:		*peGateFunction = GF_Inverter;	return true;
	default:				return false;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The row (sType) of the real 74 series gate part, if its gates are the
// logic function's and every gate has the row's inputs and a gate number
// the part has.
//
//////////////////////////////////////////////////////////////////////////
static bool FindKicadSchemLogic74Gates(SLogic74PartType* psType, SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins)
{
	EGateFunction	eGateFunction;
	size			i;
	size			j;
	int				iInputs;
	int				iIndex;

	if (!FindLogic74Part(psType, psPart->szPartType.Text()) || !GetKicadSchemGateFunction(psPart->eFunction, &eGateFunction))
	{
		return false;
	}
	if ((psType->psPart->eKind != L74K_Gates) || (psType->psPart->eGateFunction != eGateFunction))
	{
		return false;
	}

	for (i = 0; i < psPins->aszIndices.NumElements(); i++)
	{
		iInputs = 0;
		for (j = 0; j < psPins->NumPins(); j++)
		{
			if ((psPins->GetPin(j)->uiGroup == i) && !psPins->GetPin(j)->szLetters.Equals("Y"))
			{
				iInputs++;
			}
		}
		if (iInputs != psType->psPart->iInputCount)
		{
			return false;
		}
		iIndex = psPins->aszIndices.Get(i)->Empty() ? 1 : atoi(psPins->aszIndices.GetText(i));
		if ((iIndex < 1) || (iIndex > psType->iUnitCount))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The real 74 series part (see SLogic74Part) the symbol's unit is of, as
// KiCad draws it, facing from its inputs to its outputs.  A unit of a
// part drawn as units ("74LVC00_Multi") is a unit view of the part, named
// as the part; a single gate part ("1G08") is a unit view too.  A part
// drawn whole is a package.  False (and nothing added) if there's no row
// for the part or its pins aren't its row's gates.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogic74Part(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins)
{
	SLogic74PartType		sType;
	SKicadSchemLogicLayout	sLayout;
	ERotation				eRotation;
	bool					bUnit;

	if (!FindKicadSchemLogic74Gates(&sType, psPart, psPins))
	{
		return false;
	}
	bUnit = (psPart->pcLibSymbol->NumUnits() > 1) || (sType.iUnitCount == 1);
	if (bUnit && (psPins->aszIndices.NumElements() != 1))
	{
		return false;
	}

	GetKicadSchemLogicLayout(psPins, ARRAY_ELEMENT_NOT_FOUND, psPart->eFunction, &sLayout);
	eRotation = GetKicadSchemFacing(&sLayout.sInputs, &sLayout.sOutputs);
	if (bUnit)
	{
		AddLogic74Unit(psPart, (psPart->pcLibSymbol->NumUnits() > 1) ? psPart->pcSymbol->GetUnit() - 1 : 0, psPins, &sLayout, eRotation);
	}
	else
	{
		AddLogic74Package(psPart, psPins, &sLayout, eRotation);
	}
	sLayout.auiInputs.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// An allocated view of the chip, not yet initialised.
//
//////////////////////////////////////////////////////////////////////////
static CChipBlockView* NewKicadSchemChipView(ELogicBlockKind eChip)
{
	CPeripheralView*	pcPeripheral;

	if (eChip == LBK_Processor)
	{
		return NewMalloc<CW65C816View>();
	}
	if (eChip == LBK_SerialOscillator)
	{
		return NewMalloc<CLTC6903View>();
	}
	if (eChip == LBK_SDCard)
	{
		return NewMalloc<CSDCardView>();
	}
	pcPeripheral = NewMalloc<CPeripheralView>();
	pcPeripheral->SetPart(eChip);
	return pcPeripheral;
}


//////////////////////////////////////////////////////////////////////////
//
// A package (or unit) view of the part, or a memory's, turned eRotation, a
// package's pins single, as KiCad's are, and where szPinLayout (see
// CLogicBlockView) has them if it isn't NULL.
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* NewKicadSchemLogic74View(SKicadSchemLogicPart* psPart, ERotation eRotation, bool bUnit, int iUnit, const char* szPinLayout = NULL, bool bSinglePins = true)
{
	CLogic74PackageView*	pcPackage;
	CLogic74UnitView*		pcUnit;
	CMemoryView*			pcMemory;
	CChipBlockView*			pcChip;
	CProgrammableLogicView*	pcLogic;
	SLogicBlockLayout		sLayout;

	if (bUnit)
	{
		pcUnit = NewMalloc<CLogic74UnitView>();
		pcUnit->Init(0, 0, eRotation, psPart->pcSymbol->GetReference(), psPart->szFamily.Text(), false, psPart->szPartType.Text(), iUnit, KICAD_SCHEM_LOGICIM_PIN_SPACING);
		return pcUnit;
	}
	sLayout.iPinSpacing = KICAD_SCHEM_LOGICIM_PIN_SPACING;
	sLayout.szPinLayout = szPinLayout;
	sLayout.bSinglePins = bSinglePins;
	if (psPart->psMemory != NULL)
	{
		pcMemory = NewMalloc<CMemoryView>();
		pcMemory->Init(0, 0, eRotation, psPart->pcSymbol->GetReference(), psPart->szFamily.Text(), false, psPart->szPartType.Text(), psPart->szContents.Text(), &sLayout);
		return pcMemory;
	}
	if (psPart->eChip != LBK_NumKinds)
	{
		if (psPart->eChip == LBK_ProgrammableLogic)
		{
			pcLogic = NewMalloc<CProgrammableLogicView>();
			pcLogic->Init(0, 0, eRotation, psPart->pcSymbol->GetReference(), psPart->szFamily.Text(), false, psPart->szContents.Text(), &sLayout);
			return pcLogic;
		}
		pcChip = NewKicadSchemChipView(psPart->eChip);
		pcChip->Init(0, 0, eRotation, psPart->pcSymbol->GetReference(), psPart->szFamily.Text(), false, &sLayout);
		return pcChip;
	}
	pcPackage = NewMalloc<CLogic74PackageView>();
	pcPackage->Init(0, 0, eRotation, psPart->pcSymbol->GetReference(), psPart->szFamily.Text(), false, psPart->szPartType.Text(), &sLayout);
	return pcPackage;
}


//////////////////////////////////////////////////////////////////////////
//
// Unit iUnit of the part: its inputs in letter order, then its output, as
// the generic gate's.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddLogic74Unit(SKicadSchemLogicPart* psPart, int iUnit, SKicadSchemLogicPins* psPins, SKicadSchemLogicLayout* psLayout, ERotation eRotation)
{
	CComponentView*		pcUnit;
	size				uiItem;
	size				i;
	CChars				szPortName;

	pcUnit = NewKicadSchemLogic74View(psPart, eRotation, true, iUnit);
	uiItem = mcModel.AddItem(pcUnit, KSLIK_Part, &psLayout->sCentre, NULL, psPart->pcSymbol);
	for (i = 0; i < psLayout->auiInputs.NumElements(); i++)
	{
		szPortName.Init();
		CPins::CalculatePortName(&szPortName, "Input", i, psLayout->auiInputs.NumElements());
		AddPinTerminal(psPart->pcSymbol, psPins->GetPin(psLayout->auiInputs.GetValue(i))->pcPin, pcUnit->GetPortView(szPortName.Text()), uiItem);
		szPortName.Kill();
	}
	AddPinTerminal(psPart->pcSymbol, psPins->GetPin(psLayout->uiOutput)->pcPin, pcUnit->GetPortView("Output"), uiItem);
	msCounts.uiGates++;
}


//////////////////////////////////////////////////////////////////////////
//
// The whole part, each pin on the port of its name ("2B").
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddLogic74Package(SKicadSchemLogicPart* psPart, SKicadSchemLogicPins* psPins, SKicadSchemLogicLayout* psLayout, ERotation eRotation)
{
	CComponentView*			pcPackage;
	size					uiItem;
	size					i;
	CChars					szPortName;
	CChars*					pszIndex;
	CPortView*				pcPortView;
	SKicadSchemLogicPin*	psPin;

	pcPackage = NewKicadSchemLogic74View(psPart, eRotation, false, 0);
	uiItem = mcModel.AddItem(pcPackage, KSLIK_Part, &psLayout->sCentre, NULL, psPart->pcSymbol);
	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		pszIndex = psPins->aszIndices.Get(psPin->uiGroup);
		szPortName.Init();
		szPortName.Append(pszIndex->Empty() ? "1" : pszIndex->Text());
		szPortName.Append(&psPin->szLetters);
		pcPortView = pcPackage->GetPortView(szPortName.Text());
		szPortName.Kill();
		if (pcPortView != NULL)
		{
			AddPinTerminal(psPart->pcSymbol, psPin->pcPin, pcPortView, uiItem);
		}
	}
	msCounts.uiGates += psPins->aszIndices.NumElements();
}


//////////////////////////////////////////////////////////////////////////
//
// The view's port labelled szLabel (as it reads: an active low port's
// label is overlined) and inverted or not, or the only one labelled
// szLabel.  A unit's labels have no flip flop number ("1CP" is
// "CP").
//
//////////////////////////////////////////////////////////////////////////
static CPortView* FindKicadSchemLabelledPort(CComponentView* pcView, const char* szLabel, bool bNegated, bool bUnit)
{
	size		i;
	CPortView*	pcPortView;
	CPortView*	pcOnly;
	size		uiLabelled;

	if (bUnit)
	{
		while ((*szLabel >= '0') && (*szLabel <= '9'))
		{
			szLabel++;
		}
	}
	pcOnly = NULL;
	uiLabelled = 0;
	for (i = 0; i < pcView->NumPortViews(); i++)
	{
		pcPortView = pcView->GetPortView(i);
		if (CircuitPlainTextEquals(pcPortView->GetText(), szLabel))
		{
			if (pcPortView->IsInverting() == bNegated)
			{
				return pcPortView;
			}
			pcOnly = pcPortView;
			uiLabelled++;
		}
	}
	return (uiLabelled == 1) ? pcOnly : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The view's port the library symbol's pin is on, by its label: as it is,
// numbered from 0 if the symbol numbers its bits from 1 and the view
// doesn't, or by the other name it goes by.  NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
static CPortView* FindKicadSchemLogic74Port(CComponentView* pcView, CKicadSchemLibSymbol* pcLibSymbol, CKicadSchemLibPin* pcPin, bool bUnit)
{
	CChars		szLabel;
	CChars		szOther;
	CChars		szFirst;
	bool		bNegated;
	CPortView*	pcPortView;

	szLabel.Init();
	GetKicadSchemPinLabel(pcPin->GetName(), &szLabel, &bNegated);
	szOther.Init();
	szFirst.Init();
	if (GetKicadSchemZeroBasedLabel(pcLibSymbol, szLabel.Text(), &szOther, &szFirst) && (FindKicadSchemLabelledPort(pcView, szFirst.Text(), bNegated, bUnit) != NULL))
	{
		pcPortView = FindKicadSchemLabelledPort(pcView, szOther.Text(), bNegated, bUnit);
	}
	else
	{
		pcPortView = FindKicadSchemLabelledPort(pcView, szLabel.Text(), bNegated, bUnit);
		if ((pcPortView == NULL) && GetKicadSchemPinLabelAlias(szLabel.Text(), &szOther))
		{
			pcPortView = FindKicadSchemLabelledPort(pcView, szOther.Text(), bNegated, bUnit);
		}
	}
	szFirst.Kill();
	szOther.Kill();
	szLabel.Kill();
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
// The view's port for each of the unit's logic pins (not its power or
// unconnected pins), in the order of the pins.  False if a pin has none, or
// two have the same.
//
//////////////////////////////////////////////////////////////////////////
static bool MapKicadSchemLogic74Pins(CComponentView* pcView, CKicadSchemLibSymbol* pcLibSymbol, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayPortViewPtr* papcPorts, bool bUnit)
{
	size		i;
	CPortView*	pcPortView;

	papcPorts->Kill();
	papcPorts->Init();
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		pcPortView = FindKicadSchemLogic74Port(pcView, pcLibSymbol, papcPins->GetPtr(i), bUnit);
		if ((pcPortView == NULL) || (papcPorts->Find(pcPortView) != ARRAY_ELEMENT_NOT_FOUND))
		{
			return false;
		}
		papcPorts->Add(pcPortView);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The way to turn a 74 part so the pins KiCad has at pasPositions on the
// left of it are on its left: papcPorts are the pins' ports on the part
// unturned.  East if its pins aren't on both sides.
//
//////////////////////////////////////////////////////////////////////////
static ERotation GetKicadSchemLogic74Rotation(CArrayFloat64Vec2* pasPositions, CArrayPortViewPtr* papcPorts)
{
	SKicadSchemPointMean	sLeftMean;
	SKicadSchemPointMean	sRightMean;
	SFloat64Vec2			sLeft;
	SFloat64Vec2			sRight;
	size					i;

	sLeftMean.Init();
	sRightMean.Init();
	for (i = 0; i < papcPorts->NumElements(); i++)
	{
		if (papcPorts->GetPtr(i)->GetGridPosition().x < 0)
		{
			sLeftMean.Add(pasPositions->Get(i));
		}
		else
		{
			sRightMean.Add(pasPositions->Get(i));
		}
	}
	if ((sLeftMean.uiCount == 0) || (sRightMean.uiCount == 0))
	{
		return ROT_East;
	}
	sLeftMean.Get(&sLeft);
	sRightMean.Get(&sRight);
	return GetKicadSchemFacing(&sLeft, &sRight);
}


//////////////////////////////////////////////////////////////////////////
//
// The rotation that undoes eRotation.
//
//////////////////////////////////////////////////////////////////////////
static ERotation GetKicadSchemUnturned(ERotation eRotation)
{
	return IsRotationEastWest(eRotation) ? eRotation : OppositeRotation(eRotation);
}


//////////////////////////////////////////////////////////////////////////
//
// A symbol's pins with its turn undone (pasUnturned), mirrored and turned
// over as the sheet has them, and which are above or below it instead of on
// a side of it.
//
//////////////////////////////////////////////////////////////////////////
struct SKicadSchemPinSides
{
	CArrayFloat64Vec2*	pasUnturned;
	CArrayInt			aiUpright;  //1 for a pin above or below.
	SFloat64Bounds		sUpright;  //Of every pin above or below, a bus's bits too.
	SFloat64Bounds		sBounds;
	bool				bUprightRight;  //The side the ones above or below go on, and how far down it they start.
	bool				bUprightBelow;
	float64				fUprightStart;

	void	Init(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPins);
	void	IncludeUpright(CKicadSchemLibPin* pcPin, SFloat64Vec2* psPin);
	void	Kill(void);
	bool	IsUpright(size uiPin);
	bool	IsRight(size uiPin);
	bool	FindUprightSide(void);
	void	StartBelowSide(void);
	int		GetRow(size uiPin);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemPinSides::Init(CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPins)
{
	size	i;

	pasUnturned = pasPins;
	aiUpright.Init();
	sBounds.Init();
	sUpright.Init();
	bUprightRight = false;
	bUprightBelow = false;
	fUprightStart = 0;
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		aiUpright.Add(GetKicadSchemQuarterTurns(papcPins->GetPtr(i)->GetAngle()) % 2);
		sBounds.Include(pasPins->Get(i)->x, pasPins->Get(i)->y);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemPinSides::IncludeUpright(CKicadSchemLibPin* pcPin, SFloat64Vec2* psPin)
{
	if ((GetKicadSchemQuarterTurns(pcPin->GetAngle()) % 2) != 0)
	{
		sUpright.Include(psPin->x, psPin->y);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemPinSides::Kill(void)
{
	aiUpright.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemPinSides::IsUpright(size uiPin) { return aiUpright.GetValue(uiPin) != 0; }
bool SKicadSchemPinSides::IsRight(size uiPin) { return IsUpright(uiPin) ? bUprightRight : (pasUnturned->Get(uiPin)->x > (sBounds.sMinimum.x + sBounds.sMaximum.x) / 2); }


//////////////////////////////////////////////////////////////////////////
//
// A block has no pins above or below it: a symbol that has (a memory's data
// is below it) has them up the side with none.  If both sides have pins those
// below it (a W65C816's data) go on the side with fewer, a row's gap below
// them.  False if they're above it then, or both above and below, or neither
// side has pins.
//
//////////////////////////////////////////////////////////////////////////
bool SKicadSchemPinSides::FindUprightSide(void)
{
	size	i;
	size	uiLeft;
	size	uiRight;
	size	uiAbove;
	size	uiBelow;

	uiLeft = 0;
	uiRight = 0;
	uiAbove = 0;
	uiBelow = 0;
	for (i = 0; i < aiUpright.NumElements(); i++)
	{
		if (!IsUpright(i))
		{
			uiRight += IsRight(i) ? 1 : 0;
			uiLeft += IsRight(i) ? 0 : 1;
		}
		else if (pasUnturned->Get(i)->y > (sBounds.sMinimum.y + sBounds.sMaximum.y) / 2)
		{
			uiBelow++;
		}
		else
		{
			uiAbove++;
		}
	}
	bUprightRight = (uiRight == 0);
	bUprightBelow = (uiBelow != 0);
	if ((uiAbove + uiBelow) == 0)
	{
		return true;
	}
	if (((uiAbove != 0) && (uiBelow != 0)) || ((uiLeft == 0) && (uiRight == 0)))
	{
		return false;
	}
	if ((uiLeft == 0) || (uiRight == 0))
	{
		return true;
	}
	if (uiAbove != 0)
	{
		return false;
	}
	bUprightRight = (uiRight < uiLeft);
	StartBelowSide();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The pins below the symbol start a row's gap after the last on their side.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemPinSides::StartBelowSide(void)
{
	size			i;
	SFloat64Vec2*	psPin;

	for (i = 0; i < aiUpright.NumElements(); i++)
	{
		psPin = pasUnturned->Get(i);
		if (!IsUpright(i) && (IsRight(i) == bUprightRight) && (psPin->y - sBounds.sMinimum.y > fUprightStart))
		{
			fUprightStart = psPin->y - sBounds.sMinimum.y;
		}
	}
	fUprightStart += 2 * KICAD_SCHEM_LOGICIM_PIN_SPACING * KICAD_SCHEM_LOGICIM_GRID / KICAD_SCHEM_LOGICIM_SCALE;
}


//////////////////////////////////////////////////////////////////////////
//
// The pin's row down its side.  Those from above or below keep their order
// round the symbol, so their wires don't cross.
//
//////////////////////////////////////////////////////////////////////////
int SKicadSchemPinSides::GetRow(size uiPin)
{
	float64	fDown;
	float64	fLeft;
	float64	fRight;

	//On the side with fewer pins they start with the first of them; up an empty side they're as far down as they were in.
	fLeft = (fUprightStart != 0) ? sUpright.sMinimum.x : sBounds.sMinimum.x;
	fRight = (fUprightStart != 0) ? sUpright.sMaximum.x : sBounds.sMaximum.x;
	if (!IsUpright(uiPin))
	{
		fDown = pasUnturned->Get(uiPin)->y - sBounds.sMinimum.y;
	}
	else if (bUprightRight == bUprightBelow)
	{
		fDown = fUprightStart + fRight - pasUnturned->Get(uiPin)->x;
	}
	else
	{
		fDown = fUprightStart + pasUnturned->Get(uiPin)->x - fLeft;
	}
	return (int)floor(fDown / KICAD_SCHEM_LOGICIM_GRID * KICAD_SCHEM_LOGICIM_SCALE + 0.5);
}


//Pins, and where on the sheet each is.
struct SKicadSchemPlacedPins
{
	CArrayTemplatePtr<CKicadSchemLibPin>*	papcPins;
	CArrayFloat64Vec2*						pasPositions;
};


//////////////////////////////////////////////////////////////////////////
//
// The pin layout (see CLogicBlockView) that has the pins sPins, named
// paszNames, where the sheet has them, and the rotation of the part it's
// for: East for a symbol that isn't turned on its side, however it's turned
// over or mirrored, so it reads as it does on the sheet.  False if the
// symbol has pins above or below it that can't go up a side of it (see
// SKicadSchemPinSides::FindUprightSide).  sAllPins is every pin
// of the symbol, where sPins has only one of a bus's.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemLogic74PinLayout(SKicadSchemLogicPart* psPart, SKicadSchemPlacedPins sPins, SKicadSchemPlacedPins sAllPins, CArrayChars* paszNames, CChars* pszPinLayout, ERotation* peRotation)
{
	CArrayFloat64Vec2	asUnturned;
	SKicadSchemPinSides	sSides;
	SFloat64Vec2		sPosition;
	ERotation			eRotation;
	size				i;
	bool				bFits;

	eRotation = GetKicadSchemRotation(ROT_East, psPart->pcSymbol->GetAngle());
	if (IsRotationEastWest(eRotation))
	{
		eRotation = ROT_East;
	}
	asUnturned.Init();
	for (i = 0; i < sPins.pasPositions->NumElements(); i++)
	{
		sPosition = *sPins.pasPositions->Get(i);
		RotatePoint(GetKicadSchemUnturned(eRotation), &sPosition);
		asUnturned.Add(&sPosition);
	}
	sSides.Init(sPins.papcPins, &asUnturned);
	for (i = 0; i < sAllPins.pasPositions->NumElements(); i++)
	{
		sPosition = *sAllPins.pasPositions->Get(i);
		RotatePoint(GetKicadSchemUnturned(eRotation), &sPosition);
		sSides.IncludeUpright(sAllPins.papcPins->GetPtr(i), &sPosition);
	}
	bFits = sSides.FindUprightSide();
	for (i = 0; bFits && (i < asUnturned.NumElements()); i++)
	{
		CLogicBlockView::AppendPinLayout(pszPinLayout, paszNames->Get(i)->Text(), sSides.IsRight(i), sSides.GetRow(i));
	}
	sSides.Kill();
	asUnturned.Kill();
	*peRotation = eRotation;
	return bFits;
}


//////////////////////////////////////////////////////////////////////////
//
// How the part is drawn: a whole part's pins are where the sheet has them
// (see GetKicadSchemLogic74PinLayout).  A unit, or a part whose pins can't
// be, has its own drawing turned the way KiCad turned it, from which side
// of the part's middle each pin's port is on, unturned (see
// GetKicadSchemLogic74Rotation), and pszPinLayout is empty.  False if a
// logic pin has no port, or there are no logic pins.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemLogic74Turn(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, bool bUnit, int iUnit, ERotation* peRotation, CChars* pszPinLayout)
{
	CComponentView*		pcView;
	CArrayPortViewPtr	apcPorts;
	CArrayChars			aszNames;
	size				i;
	bool				bMapped;

	if (papcPins->NumElements() == 0)
	{
		return false;
	}
	pcView = NewKicadSchemLogic74View(psPart, ROT_East, bUnit, iUnit);
	apcPorts.Init();
	bMapped = MapKicadSchemLogic74Pins(pcView, psPart->pcLibSymbol, papcPins, &apcPorts, bUnit);
	aszNames.Init();
	for (i = 0; bMapped && (i < apcPorts.NumElements()); i++)
	{
		aszNames.Add(apcPorts.GetPtr(i)->GetPortName(0));
	}
	if (bMapped && (bUnit || !GetKicadSchemLogic74PinLayout(psPart, { papcPins, pasPositions }, { papcPins, pasPositions }, &aszNames, pszPinLayout, peRotation)))
	{
		*peRotation = GetKicadSchemLogic74Rotation(pasPositions, &apcPorts);
	}
	aszNames.Kill();
	apcPorts.Kill();
	SafeKill(pcView);
	return bMapped;
}


//////////////////////////////////////////////////////////////////////////
//
// A real 74 series part that isn't gates (see SLogic74Part): a package of
// the whole part, or a unit of a part KiCad draws as units (a 74LVC74's
// flip flop).  False (and nothing added) if a logic pin has no port.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogic74Block(SKicadSchemLogicPart* psPart)
{
	SLogic74PartType	sType;
	bool				bUnit;

	if (!FindLogic74Part(&sType, psPart->szPartType.Text()) || (sType.psPart->eKind != L74K_Block))
	{
		return false;
	}
	bUnit = (psPart->pcLibSymbol->NumUnits() > 1) && (sType.iUnitCount > 1);
	return AddLogicBlock(psPart, bUnit, bUnit ? psPart->pcSymbol->GetUnit() - 1 : 0, !bUnit && sType.psPart->sParams.Has(LBF_Buses));
}


//////////////////////////////////////////////////////////////////////////
//
// A memory (see SMemoryPart), or a chip with a view of its own, with its
// contents if it can have any.  False (and nothing added) if a logic pin has
// no port.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddChip(SKicadSchemLogicPart* psPart)
{
	if ((psPart->psMemory != NULL) || (psPart->eChip == LBK_ProgrammableLogic))
	{
		FindContents(psPart);
	}
	return AddLogicBlock(psPart, false, 0, true);
}


//////////////////////////////////////////////////////////////////////////
//
// The file of the symbol's Contents field, found as a board's schematic is.
// The board source, if there is one, is told of a file that isn't there and
// of a flash without the field, which reads $FF, or programmable logic, which
// does nothing.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::FindContents(SKicadSchemLogicPart* psPart)
{
	const char*	szContents;
	CChars		szFullPath;
	CFileUtil	cFileUtil;

	if (mpcBoardSource == NULL)
	{
		return;
	}
	szContents = GetBoardField(psPart->pcSymbol, psPart->pcLibSymbol, KICAD_SCHEM_CONTENTS_PROPERTY);
	if (szContents == NULL)
	{
		if ((psPart->psMemory == NULL) || psPart->psMemory->bFlash)
		{
			AddBoardFault(psPart->pcSymbol, KSBF_NoContents, "no Contents field");
		}
		return;
	}
	if (!mpcBoardSource->ResolvePath(szContents, GetSchematicPath(), &szFullPath))
	{
		AddBoardFault(psPart->pcSymbol, KSBF_NoContents, szContents);
		return;
	}
	if (!cFileUtil.Exists(szFullPath.Text()))
	{
		AddBoardFault(psPart->pcSymbol, KSBF_NoContents, szContents);
	}
	psPart->szContents.Set(&szFullPath);
	szFullPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A 74 series part's or a memory's block.  Each KiCad pin is on the port its
// name labels (see GetKicadSchemPinLabel), and the view has its pins where
// the sheet does (see GetKicadSchemLogic74Turn), or its buses if it has any
// and they fit (see AddLogic74Buses).  False (and nothing added) if a logic
// pin has no port.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogicBlock(SKicadSchemLogicPart* psPart, bool bUnit, int iUnit, bool bBuses)
{
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPins;
	CArrayFloat64Vec2						asPositions;
	bool									bMapped;
	ERotation								eRotation;
	CChars									szPinLayout;

	apcPins.Init();
	asPositions.Init();
	CollectLogic74Pins(psPart, &apcPins, &asPositions);
	szPinLayout.Init();
	bMapped = GetKicadSchemLogic74Turn(psPart, &apcPins, &asPositions, bUnit, iUnit, &eRotation, &szPinLayout);
	if (bMapped && (!bBuses || !AddLogic74Buses(psPart, &apcPins, &asPositions)))
	{
		AddLogic74BlockView(psPart, &apcPins, &asPositions, NewKicadSchemLogic74View(psPart, eRotation, bUnit, iUnit, szPinLayout.Text()), bUnit);
	}
	szPinLayout.Kill();
	asPositions.Kill();
	apcPins.Kill();
	return bMapped;
}


//////////////////////////////////////////////////////////////////////////
//
// Where the view's position goes for its ports to be as near as they can
// to their pins: exactly on them, up and down, if it has their layout, and
// as far in from them on the left as on the right.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemLogic74Centre(CArrayFloat64Vec2* pasPositions, CArrayPortViewPtr* papcPorts, SFloat64Vec2* psCentre)
{
	size			i;
	SInt32Vec2		sPort;
	SFloat64Vec2*	psPosition;
	SFloat64Bounds	sBounds;

	sBounds.Init();
	for (i = 0; i < pasPositions->NumElements(); i++)
	{
		psPosition = pasPositions->Get(i);
		sPort = papcPorts->GetPtr(i)->GetGridPosition();
		sBounds.Include(psPosition->x - sPort.x * KICAD_SCHEM_LOGICIM_GRID / KICAD_SCHEM_LOGICIM_SCALE, psPosition->y - sPort.y * KICAD_SCHEM_LOGICIM_GRID / KICAD_SCHEM_LOGICIM_SCALE);
	}
	psCentre->Init((sBounds.sMinimum.x + sBounds.sMaximum.x) / 2, (sBounds.sMinimum.y + sBounds.sMaximum.y) / 2);
}


//////////////////////////////////////////////////////////////////////////
//
// The bus view's ports, in order, as the sheet has them: where each one's
// pin is (the fourth line's, for a bus, near its middle and on the pins'
// grid), its name in a pin layout, and its bus and lines if it is one.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicBusPorts::Init(void)
{
	asPositions.Init();
	aszNames.Init();
	auiFirstPins.Init();
	asBuses.Init();
	apcLines.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicBusPorts::Kill(void)
{
	apcLines.Kill();
	asBuses.Kill();
	auiFirstPins.Kill();
	aszNames.Kill();
	asPositions.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The next port, its bits the pins papcPorts has on the single pins of its
// names.  False if a bit has no pin, or the lines of a bus aren't one bus's
// in order (see CKicadSchemLogicimBuses::FindBusLines).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogic74BusPort(SKicadSchemLogicPart* psPart, CPortView* pcPortView, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CArrayPortViewPtr* papcPorts, SKicadSchemLogicBusPorts* psPorts)
{
	CArrayTemplatePtr<CKicadSchemSubnet>	apcLines;
	SKicadSchemLogicimBusPort				sBus;
	size									uiBits;
	size									uiBit;
	size									uiPin;
	bool									bFits;
	CChars									szName;

	uiBits = pcPortView->NumPortNames();
	bFits = true;
	apcLines.Init();
	for (uiBit = 0; (uiBit < uiBits) && bFits; uiBit++)
	{
		for (uiPin = 0; (uiPin < papcPorts->NumElements()) && (StringCompare(papcPorts->GetPtr(uiPin)->GetPortName(0), pcPortView->GetPortName(uiBit)) != 0); uiPin++)
		{
		}
		bFits = (uiPin < papcPorts->NumElements());
		if (!bFits)
		{
			break;
		}
		apcLines.Add(mpcNetlist->GetPinSubnet(psPart->pcSymbol, papcPins->GetPtr(uiPin)));
		if (uiBit == 0)
		{
			psPorts->auiFirstPins.Add(uiPin);
		}
		if (uiBit == (uiBits - 1) / 2)
		{
			psPorts->asPositions.Add(pasPositions->Get(uiPin));
		}
	}

	memset(&sBus, 0, sizeof(SKicadSchemLogicimBusPort));
	szName.Init(pcPortView->GetPortName(0));
	if (bFits && (uiBits > 1))
	{
		szName.RemoveLastCharacter();  //The bit: "D0" is bit 0 of "D".
		bFits = mcBuses.FindBusLines(&apcLines, &sBus);
	}
	psPorts->aszNames.Add(szName.Text());
	szName.Kill();
	psPorts->asBuses.Add(&sBus);
	for (uiBit = 0; (uiBit < apcLines.NumElements()) && (uiBits > 1); uiBit++)
	{
		psPorts->apcLines.Add(apcLines.GetPtr(uiBit));
	}
	apcLines.Kill();
	return bFits;
}


//////////////////////////////////////////////////////////////////////////
//
// The part drawn with its buses, each a port on the side the symbol has its
// lines, if all of them are a bus's in order; False, and nothing added, if
// one isn't.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddLogic74Buses(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions)
{
	CComponentView*				pcSingles;
	CComponentView*				pcBuses;
	CComponentView*				pcView;
	CArrayPortViewPtr			apcSinglePorts;
	SKicadSchemLogicBusPorts	sPorts;
	size						i;
	bool						bFits;

	pcSingles = NewKicadSchemLogic74View(psPart, ROT_East, false, 0);
	pcBuses = NewKicadSchemLogic74View(psPart, ROT_East, false, 0, NULL, false);
	apcSinglePorts.Init();
	sPorts.Init();
	//noinspection DuplicatedCode: maps the pins and adds the ports; the others only make and kill two views as it does.
	bFits = MapKicadSchemLogic74Pins(pcSingles, psPart->pcLibSymbol, papcPins, &apcSinglePorts, false);
	for (i = 0; (i < pcBuses->NumPortViews()) && bFits; i++)
	{
		bFits = AddLogic74BusPort(psPart, pcBuses->GetPortView(i), papcPins, pasPositions, &apcSinglePorts, &sPorts);
	}
	if (bFits)
	{
		pcView = AddLogic74BusView(psPart, papcPins, pasPositions, pcBuses, &sPorts);
		for (i = 0; i < papcPins->NumElements(); i++)
		{
			pcView->AddSchematicPin(apcSinglePorts.GetPtr(i)->GetPortName(0), papcPins->GetPtr(i)->GetNumber());
		}
	}
	sPorts.Kill();
	apcSinglePorts.Kill();
	SafeKill(pcBuses);
	SafeKill(pcSingles);
	return bFits;
}


//////////////////////////////////////////////////////////////////////////
//
// The part's view with its buses, laid out as psPorts has its ports, which
// are pcUnplaced's in order: each bus on its bus, and each other port on its
// pin.  Its schematic's pins are still to be added.
//
//////////////////////////////////////////////////////////////////////////
CComponentView* CKicadSchemLogicimConverter::AddLogic74BusView(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CComponentView* pcUnplaced, SKicadSchemLogicBusPorts* psPorts)
{
	CComponentView*							pcView;
	CArrayPortViewPtr						apcPorts;
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPortPins;
	CArrayTemplatePtr<CKicadSchemSubnet>	apcLines;
	SKicadSchemLogicimBusPort*				psBus;
	ERotation								eRotation;
	CChars									szPinLayout;
	SFloat64Vec2							sCentre;
	size									uiItem;
	size									uiPin;
	size									uiLine;
	size									i;
	size									j;

	apcPorts.Init();
	apcPortPins.Init();
	for (i = 0; i < pcUnplaced->NumPortViews(); i++)
	{
		apcPorts.Add(pcUnplaced->GetPortView(i));
		apcPortPins.Add(papcPins->GetPtr(psPorts->auiFirstPins.GetValue(i)));
	}
	szPinLayout.Init();
	if (!GetKicadSchemLogic74PinLayout(psPart, { &apcPortPins, &psPorts->asPositions }, { papcPins, pasPositions }, &psPorts->aszNames, &szPinLayout, &eRotation))
	{
		eRotation = GetKicadSchemLogic74Rotation(&psPorts->asPositions, &apcPorts);
	}
	apcPortPins.Kill();
	pcView = NewKicadSchemLogic74View(psPart, eRotation, false, 0, szPinLayout.Text(), false);
	szPinLayout.Kill();
	apcPorts.ReInit();
	for (i = 0; i < pcView->NumPortViews(); i++)
	{
		apcPorts.Add(pcView->GetPortView(i));
	}
	GetKicadSchemLogic74Centre(&psPorts->asPositions, &apcPorts, &sCentre);
	uiItem = mcModel.AddItem(pcView, KSLIK_Part, &sCentre, NULL, psPart->pcSymbol);

	uiLine = 0;
	for (i = 0; i < apcPorts.NumElements(); i++)
	{
		psBus = psPorts->asBuses.Get(i);
		uiPin = psPorts->auiFirstPins.GetValue(i);
		if (psBus->uiNumBits == 0)
		{
			AddPinTerminal(psPart->pcSymbol, papcPins->GetPtr(uiPin), apcPorts.GetPtr(i), uiItem);
			continue;
		}
		apcLines.Init();
		for (j = 0; j < psBus->uiNumBits; j++)
		{
			apcLines.Add(psPorts->apcLines.GetPtr(uiLine + j));
		}
		uiLine += psBus->uiNumBits;
		psBus->pcPortView = apcPorts.GetPtr(i);
		mcBuses.AddBusPort(psBus, &apcLines, pasPositions->Get(uiPin), uiItem);
		apcLines.Kill();
	}
	apcPorts.Kill();
	msCounts.uiBlocks++;
	return pcView;
}


//////////////////////////////////////////////////////////////////////////
//
// The block's view where its pins are, each pin on its port.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddLogic74BlockView(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions, CComponentView* pcView, bool bUnit)
{
	CArrayPortViewPtr	apcPorts;
	SFloat64Vec2		sCentre;
	size				i;
	size				uiItem;

	apcPorts.Init();
	MapKicadSchemLogic74Pins(pcView, psPart->pcLibSymbol, papcPins, &apcPorts, bUnit);
	GetKicadSchemLogic74Centre(pasPositions, &apcPorts, &sCentre);
	uiItem = mcModel.AddItem(pcView, KSLIK_Part, &sCentre, NULL, psPart->pcSymbol);
	for (i = 0; i < papcPins->NumElements(); i++)
	{
		AddPinTerminal(psPart->pcSymbol, papcPins->GetPtr(i), apcPorts.GetPtr(i), uiItem);
	}
	apcPorts.Kill();
	msCounts.uiBlocks++;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the symbol is a unit of a part drawn as units with only the
// part's power pins on it, which aren't drawn: no chip.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsPowerUnit(SKicadSchemLogicPart* psPart)
{
	CArrayTemplatePtr<CKicadSchemLibPin>	apcPins;
	CArrayFloat64Vec2						asPositions;
	bool									bPowerUnit;

	if (psPart->pcLibSymbol->NumUnits() <= 1)
	{
		return false;
	}
	apcPins.Init();
	asPositions.Init();
	CollectLogic74Pins(psPart, &apcPins, &asPositions);
	bPowerUnit = (apcPins.NumElements() == 0);
	asPositions.Kill();
	apcPins.Kill();
	return bPowerUnit;
}


//////////////////////////////////////////////////////////////////////////
//
// The unit's logic pins (not its power or unconnected pins, nor those its
// chip's model has none of) and where KiCad has them on the sheet.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::CollectLogic74Pins(SKicadSchemLogicPart* psPart, CArrayTemplatePtr<CKicadSchemLibPin>* papcPins, CArrayFloat64Vec2* pasPositions)
{
	size				i;
	CKicadSchemLibPin*	pcPin;
	SFloat64Vec2		sPosition;

	for (i = 0; i < psPart->pcLibSymbol->NumPins(); i++)
	{
		pcPin = psPart->pcLibSymbol->GetPin(i);
		if (!psPart->pcSymbol->IsUnitPin(pcPin) || (pcPin->GetType() == KSPT_PowerIn) || (pcPin->GetType() == KSPT_NoConnect) || IsKicadSchemPowerPinName(pcPin->GetName()) || IsKicadSchemUnmodelledPin(psPart->eChip, pcPin->GetName()))
		{
			continue;
		}
		papcPins->Add(pcPin);
		mpcFile->GetPinPosition(&sPosition, psPart->pcSymbol, pcPin);
		pasPositions->Add(&sPosition);
	}
}
