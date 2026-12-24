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
#ifndef __CIRCUIT_POWER_UPS_H__
#define __CIRCUIT_POWER_UPS_H__
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "MicroprocessorLib/LogicPort.h"


//How many random states a circuit is run from.  Each is run with all of its bits the other way round too.
#define CIRCUIT_POWER_UP_STATES			2

//The most outputs a chip has that is only flip-flops, two of them with both outputs: a bigger one that isn't reset holds
//data as a rule.
#define CIRCUIT_POWER_UP_FLIP_FLOP_PINS	4

//How many of a simulation's times are run between looks at which outputs are changing.
#define CIRCUIT_POWER_UP_EVENTS			5


class CCircuitEditor;
class CCircuitSignalFaults;
class CCircuitTestRun;
class CCircuitView;
class CIntegratedCircuit;
struct SCircuitTest;
struct SProjectFile;


//A chip's pin after the reset, in every run so far.
struct SPowerUpPin
{
	EPortWritten	eWritten;  //In the first run.
	bool			bDiffers;  //It wasn't so in all of them,
	bool			bRunning;  //or it goes on changing, as a clock does.
	bool			bFollowed;  //Where its level goes has been looked at.
};


//Finds what a circuit's reset leaves as it powered up: runs a test to the end of its first reset from several starting
//states, and looks for the chips' outputs that aren't the same after them all.  Which outputs go on changing in the row's
//second half is left out, as that is a clock that runs or something it clocks.
//
//The reset is a column with Reset in its name, active low if its name starts with a bar, that the test drives active and
//then not.  One that ends in a row's pulse has ended in that row.
//
//An output is told of if it's of a chip that remembers.  It's a fault if the chip is only flip-flops, or if a clock, an
//enable or a reset changes with it, through gates or straight.  Other data isn't, as a register's first value rarely
//matters, and is told of apart (CCircuitSignalFaults::NumUnchecked).
//
//The circuit is made the same way for each run, so its pins are always in the same order.
//Design page: Docs/logicim/design.md
class CCircuitPowerUps
{
protected:
	CArrayTemplate<SPowerUpPin>		masPins;
	CArrayTemplatePtr<CLogicPort>	mapcPorts;  //Of the run in hand.

public:
	void		Init(void);
	void		Kill(void);

	void		Check(CCircuitEditor* pcEditor, SProjectFile* psFile, SCircuitTest* psTest, CCircuitSignalFaults* pcFaults);
	static bool	FindResetEnd(SCircuitTest* psTest, CCircuitView* pcCircuit, size* puiRow);

protected:
	void		Run(CCircuitTestRun* pcRun, size uiRow, bool bFirst);
	void		GetPorts(CCircuitTestRun* pcRun);
	void		AddFaults(CCircuitTestRun* pcRun, const char* szSchematic, CCircuitSignalFaults* pcFaults);
	CLogicPort*	FindControl(CLogicPort* pcOutput);
	CLogicPort*	FindControlOn(CTrace* pcTrace);
	CLogicPort*	FindControlThrough(CIntegratedCircuit* pcChip);
};


#endif // __CIRCUIT_POWER_UPS_H__

