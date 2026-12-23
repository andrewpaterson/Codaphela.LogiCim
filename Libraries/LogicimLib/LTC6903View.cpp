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
#include "MicroprocessorLib/LTC6903.h"
#include "LTC6903View.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CLTC6903View::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole	asRoles[LTCR_Count];
	size			uiRoles;

	uiRoles = CLTC6903::GetRoles(asRoles);
	return &OTMalloc<CLTC6903>(pcSimulation, mszName.Text(), OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLTC6903View::GetType(void) { return LTC6903_TYPE; }
const char* CLTC6903View::GetXMLName(void) const { return "LTC6903"; }
ELogicBlockKind CLTC6903View::GetBlockKind(void) const { return LBK_SerialOscillator; }
const char* CLTC6903View::GetPartType(void) const { return LTC6903_TYPE; }
const char* CLTC6903View::GetDescription(void) const { return "Oscillator"; }
const char* CLTC6903View::GetPartNumber(void) const { return LTC6903_TYPE; }

