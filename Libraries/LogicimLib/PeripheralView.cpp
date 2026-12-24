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
#include "MicroprocessorLib/GroupPins.h"
#include "MicroprocessorLib/LineTransceiver.h"
#include "MicroprocessorLib/RealTimeClock.h"
#include "MicroprocessorLib/SynchronousDRAM.h"
#include "MicroprocessorLib/TL16C550Chip.h"
#include "MicroprocessorLib/W65C22Chip.h"
#include "CircuitTest.h"
#include "PeripheralView.h"


#define PERIPHERAL_MAX_ROLES	32


//////////////////////////////////////////////////////////////////////////
//
// The chip of the class, on uiGroups groups of its roles' pins.
//
//////////////////////////////////////////////////////////////////////////
template<class M, size uiGroups>
static CIntegratedCircuit* NewPeripheral(CSubcircuitSimulation* pcSimulation, const char* szName, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole	asRoles[PERIPHERAL_MAX_ROLES];
	size			uiRoles;

	uiRoles = M::GetRoles(asRoles);
	return &OTMalloc<M>(pcSimulation, szName, OTMalloc<CGroupPins>(uiGroups, asRoles, uiRoles, pcFamily));
}


static const SPeripheralPart gasPeripheralParts[] =
{
	{ LBK_LineTransceiver,		"LineTransceiver",		"RS-232 Transceiver",	"MAX232E",		false,	5,	NewPeripheral<CLineTransceiver, 2> },
	{ LBK_RealTimeClock,		"RealTimeClock",		"Real Time Clock",		"BQ4802LY",		true,	5,	NewPeripheral<CRealTimeClock, 1> },
	{ LBK_ParallelInterface,	"W65C22",				"Parallel Interface",	"W65C22S",		true,	5,	NewPeripheral<CW65C22Chip, 1> },
	{ LBK_SerialInterface,		"TL16C550",				"Serial Interface",		"TL16C550D",	true,	7,	NewPeripheral<CTL16C550Chip, 1> },
	{ LBK_SynchronousMemory,	"SynchronousDRAM",		"SDRAM",				"AS4C32M8SA",	true,	5,	NewPeripheral<CSynchronousDRAM, 1> },
};


//////////////////////////////////////////////////////////////////////////
//
// Which chip it is.
//
//////////////////////////////////////////////////////////////////////////
void CPeripheralView::SetPart(ELogicBlockKind eKind)
{
	size	i;

	for (i = 0; i < sizeof(gasPeripheralParts) / sizeof(SPeripheralPart); i++)
	{
		if (gasPeripheralParts[i].eKind == eKind)
		{
			mpsPart = &gasPeripheralParts[i];
			return;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CPeripheralView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	return mpsPart->fCreate(pcSimulation, mszName.Text(), pcFamily);
}


ECircuitTestChange CPeripheralView::GetTestChange(void) { return (GetBlockKind() == LBK_RealTimeClock) ? CTC_ResetTime : CTC_None; }


//////////////////////////////////////////////////////////////////////////
//
// A real time clock ignores writes for less time after its power is good,
// as the real time is too long to simulate where there's a clock running.
//
//////////////////////////////////////////////////////////////////////////
bool CPeripheralView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	if (GetBlockKind() != LBK_RealTimeClock)
	{
		return CChipBlockView::ChangeForTest(pcComponent, psPart, pszReason);
	}
	if ((psPart->iResetTime < 0) || !psPart->szContents.Empty())
	{
		pszReason->Append("a real time clock needs a reset time and no contents");
		return false;
	}
	((CRealTimeClock*)pcComponent)->SetProtectTime(psPart->iResetTime);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CPeripheralView::GetType(void) { return mpsPart->szPart; }
const char* CPeripheralView::GetXMLName(void) const { return mpsPart->szXMLName; }
ELogicBlockKind CPeripheralView::GetBlockKind(void) const { return mpsPart->eKind; }
const char* CPeripheralView::GetPartType(void) const { return mpsPart->szPart; }
const char* CPeripheralView::GetDescription(void) const { return mpsPart->szDescription; }
const char* CPeripheralView::GetPartNumber(void) const { return mpsPart->szPart; }
bool CPeripheralView::CanHaveBuses(void) const { return mpsPart->bBuses; }
int CPeripheralView::GetBlockHalfWidth(void) const { return mpsPart->iHalfWidth; }

