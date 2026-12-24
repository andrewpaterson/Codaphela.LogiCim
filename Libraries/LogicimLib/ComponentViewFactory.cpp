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
#include "BaseLib/StringHelper.h"
#include "AndGateView.h"
#include "OrGateView.h"
#include "BufferView.h"
#include "Logic74View.h"
#include "LogicBlockView.h"
#include "PowerSourceView.h"
#include "ValueView.h"
#include "FlipFlopView.h"
#include "CounterView.h"
#include "ClockView.h"
#include "ContactSwitchView.h"
#include "PowerSwitchView.h"
#include "ResetSupervisorView.h"
#include "SegmentDisplayView.h"
#include "SwitchDebouncerView.h"
#include "MemoryView.h"
#include "RCFilterView.h"
#include "AnalogComparatorView.h"
#include "PullView.h"
#include "LabelView.h"
#include "TunnelView.h"
#include "PlugView.h"
#include "W65C816View.h"
#include "LTC6903View.h"
#include "PeripheralView.h"
#include "ProgrammableLogicView.h"
#include "SDCardView.h"
#include "65C64View.h"
#include "OscilloscopeView.h"
#include "SplitterView.h"
#include "SubcircuitInstanceView.h"
#include "RegulatorView.h"
#include "ComponentViewFactory.h"


typedef CComponentView* (*NewComponentViewFunction)(void);


struct SComponentViewType
{
	const char*					szXMLName;
	NewComponentViewFunction	fNew;
};


//////////////////////////////////////////////////////////////////////////
//
// An allocated view of the class, not yet initialised: LoadXML or
// InitFromProperties does that.
//
//////////////////////////////////////////////////////////////////////////
template<class M>
CComponentView* NewComponentViewOfClass(void)
{
	return NewMalloc<M>();
}


//////////////////////////////////////////////////////////////////////////
//
// The same for a peripheral, of the kind.
//
//////////////////////////////////////////////////////////////////////////
template<ELogicBlockKind eKind>
CComponentView* NewPeripheralView(void)
{
	CPeripheralView*	pcView;

	pcView = NewMalloc<CPeripheralView>();
	pcView->SetPart(eKind);
	return pcView;
}


//Every view a circuit file can hold, by the element name its GetXMLName gives.
SComponentViewType gasComponentViewTypes[] =
{
	{ "AndGate", NewComponentViewOfClass<CAndGateView> },
	{ "NandGate", NewComponentViewOfClass<CNandGateView> },
	{ "OrGate", NewComponentViewOfClass<COrGateView> },
	{ "NorGate", NewComponentViewOfClass<CNorGateView> },
	{ "XorGate", NewComponentViewOfClass<CXorGateView> },
	{ "XnorGate", NewComponentViewOfClass<CXnorGateView> },
	{ "Buffer", NewComponentViewOfClass<CBufferView> },
	{ "Inverter", NewComponentViewOfClass<CInverterView> },
	{ "Logic74Package", NewComponentViewOfClass<CLogic74PackageView> },
	{ "Logic74Unit", NewComponentViewOfClass<CLogic74UnitView> },
	{ "Register", NewComponentViewOfClass<CRegisterView> },
	{ "Latch", NewComponentViewOfClass<CLatchView> },
	{ "BusBuffer", NewComponentViewOfClass<CBusBufferView> },
	{ "BusTransceiver", NewComponentViewOfClass<CBusTransceiverView> },
	{ "Multiplexer", NewComponentViewOfClass<CMultiplexerView> },
	{ "Decoder", NewComponentViewOfClass<CDecoderView> },
	{ "Adder", NewComponentViewOfClass<CAdderView> },
	{ "Comparator", NewComponentViewOfClass<CComparatorView> },
	{ "Ground", NewComponentViewOfClass<CGroundView> },
	{ "Constant", NewComponentViewOfClass<CConstantView> },
	{ "Probe", NewComponentViewOfClass<CProbeView> },
	{ "DTypeFlipFlop", NewComponentViewOfClass<CDTypeFlipFlopView> },
	{ "Counter", NewComponentViewOfClass<CCounterView> },
	{ "Memory", NewComponentViewOfClass<CMemoryView> },
	{ "Clock", NewComponentViewOfClass<CClockView> },
	{ "ResetSupervisor", NewComponentViewOfClass<CResetSupervisorView> },
	{ "Switch", NewComponentViewOfClass<CContactSwitchView> },
	{ "SwitchDebouncer", NewComponentViewOfClass<CSwitchDebouncerView> },
	{ "PowerSwitch", NewComponentViewOfClass<CPowerSwitchView> },
	{ "SegmentDisplay", NewComponentViewOfClass<CSegmentDisplayView> },
	{ "RCFilter", NewComponentViewOfClass<CRCFilterView> },
	{ "AnalogComparator", NewComponentViewOfClass<CAnalogComparatorView> },
	{ "Pull", NewComponentViewOfClass<CPullView> },
	{ "PositivePower", NewComponentViewOfClass<CPositivePowerView> },
	{ "Regulator", NewComponentViewOfClass<CRegulatorView> },
	{ "Pin", NewComponentViewOfClass<CPinView> },
	{ "LTC6903", NewComponentViewOfClass<CLTC6903View> },
	{ "ProgrammableLogic", NewComponentViewOfClass<CProgrammableLogicView> },
	{ "SDCard", NewComponentViewOfClass<CSDCardView> },
	{ "LineTransceiver", NewPeripheralView<LBK_LineTransceiver> },
	{ "RealTimeClock", NewPeripheralView<LBK_RealTimeClock> },
	{ "W65C22", NewPeripheralView<LBK_ParallelInterface> },
	{ "TL16C550", NewPeripheralView<LBK_SerialInterface> },
	{ "SynchronousDRAM", NewPeripheralView<LBK_SynchronousMemory> },
	{ "W65C816", NewComponentViewOfClass<CW65C816View> },
	{ "MPU65C64", NewComponentViewOfClass<C65C64View> },
	{ "Oscilloscope", NewComponentViewOfClass<COscilloscopeView> },
	{ "Splitter", NewComponentViewOfClass<CSplitterView> },
	{ "Tunnel", NewComponentViewOfClass<CTunnelView> },
	{ "Plug", NewComponentViewOfClass<CPlugView> },
	{ "Label", NewComponentViewOfClass<CLabelView> },
	{ "Subcircuit", NewComponentViewOfClass<CSubcircuitInstanceView> },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CComponentView* NewComponentView(const char* szXMLName)
{
	size	uiType;

	uiType = FindStringInTable(szXMLName, &gasComponentViewTypes[0].szXMLName, sizeof(gasComponentViewTypes[0]), NumComponentViewTypes());
	if (uiType == ARRAY_ELEMENT_NOT_FOUND)
	{
		return NULL;
	}
	return gasComponentViewTypes[uiType].fNew();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size NumComponentViewTypes(void)
{
	return sizeof(gasComponentViewTypes) / sizeof(SComponentViewType);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* GetComponentViewXMLName(size uiIndex)
{
	if (uiIndex >= NumComponentViewTypes())
	{
		return NULL;
	}
	return gasComponentViewTypes[uiIndex].szXMLName;
}

