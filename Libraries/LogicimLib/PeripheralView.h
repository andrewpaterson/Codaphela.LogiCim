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
#ifndef __PERIPHERAL_VIEW_H__
#define __PERIPHERAL_VIEW_H__
#include "ChipBlockView.h"


//A chip a processor's board has beside its memories: what its block and its element in a circuit's file are called, and the
//model it's simulated by.  szPart is its rows' in PropagationTimes.csv.
struct SPeripheralPart
{
	ELogicBlockKind		eKind;
	const char*			szXMLName;
	const char*			szDescription;
	const char*			szPart;
	bool				bBuses;
	int					iHalfWidth;
	CIntegratedCircuit*	(*fCreate)(CSubcircuitSimulation* pcSimulation, const char* szName, CFamilyVoltageConfiguration* pcFamily);
};


//A W65C22S, a TL16C550D, a BQ4802LY, a MAX232E or an AS4C32M8SA: one of SPeripheralPart's rows, set before anything else.
class CPeripheralView : public CChipBlockView
{
CONSTRUCTABLE(CPeripheralView);
protected:
	const SPeripheralPart*	mpsPart;

public:
			void					SetPart(ELogicBlockKind eKind);

	virtual const char*				GetType(void) override;
	virtual const char*				GetXMLName(void) const override;
	virtual ELogicBlockKind			GetBlockKind(void) const override;
	virtual const char*				GetPartType(void) const override;
	virtual const char*				GetDescription(void) const override;
	virtual const char*				GetPartNumber(void) const override;
	virtual ECircuitTestChange		GetTestChange(void) override;
	virtual bool					ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason) override;
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) override;

protected:
	virtual	bool					CanHaveBuses(void) const override;
	virtual	int						GetBlockHalfWidth(void) const override;
};


#endif // __PERIPHERAL_VIEW_H__

