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
#ifndef __CIRCUIT_SIGNAL_FAULTS_H__
#define __CIRCUIT_SIGNAL_FAULTS_H__
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "BaseLib/Chars.h"


//The shortest fight of two outputs that is a fault, in nanoseconds: shorter ones are a bus changing hands.
#define CIRCUIT_SIGNAL_SHORTEST_FIGHT	1


class CCircuitTestRun;
class CPort;


//What a circuit's signals can do as a test runs that its pins may not show (see CSignalWatch).
enum ECircuitSignalFault
{
	CSF_Fight,  //Two outputs drive a net to different levels.
	CSF_Floating,  //A chip's clock, enable or reset that nothing drives.
	CSF_FloatingTaken,  //An input that nothing drives as a clock takes it in.
};


//A chip's pin, as the schematic its circuit was converted from has it.
struct SCircuitSignalPin
{
	CChars	szPlace;  //The names of the instances down to the chip's circuit, "B3/B2".
	CChars	szPart;
	CChars	szSymbol;  //By its id in the schematic, empty if it was drawn in LogiCim.
	CChars	szPin;  //Its number, empty if that isn't known.
	CChars	szPort;

	void	Init(void);
	void	Kill(void);
	void	Copy(SCircuitSignalPin* psPin);
	bool	IsSamePart(SCircuitSignalPin* psPin);
	int		Compare(SCircuitSignalPin* psPin);
};


//A fault of a circuit's signals, at the lowest numbered of the chip's pins that have it.
struct SCircuitSignalFault
{
	ECircuitSignalFault	eFault;
	CChars				szSchematic;  //Of the circuit tested.
	SCircuitSignalPin	sPin;
	SCircuitSignalPin	sOther;  //What it fights, or the clock that takes it in.  A supply has no pin.
	float32				fOhms;  //Between the two, of the resistors their chips have in series (CLogicPort::SetSeriesResistance).
	CArrayChars			aszPins;  //The ports that have it, each once.
	int64				iLongest;  //Not of one taken in.
	bool				bAssumed;  //It rests on a time that is only assumed (CLogicPort::SetLetGoAssumed).
	CChars				szTest;  //Where it was longest.
	size				uiRow;

	void	Init(ECircuitSignalFault eFault, const char* szSchematic);
	void	Kill(void);
};


//The faults of the circuits' signals that tests find, those of two chips as one however many of their pins have it and
//however many tests find it.
class CCircuitSignalFaults
{
protected:
	CArrayTemplatePtr<SCircuitSignalFault>	mapsFaults;

public:
	void					Init(void);
	void					Kill(void);

	void					Add(CCircuitTestRun* pcRun, const char* szSchematic);
	size					NumFaults(void) const;
	SCircuitSignalFault*	GetFault(size uiIndex);

protected:
	void					Add(CCircuitTestRun* pcRun, SCircuitSignalFault* psFault, CPort* pcPort, CPort* pcOther, int64 iAt);
};


#endif // __CIRCUIT_SIGNAL_FAULTS_H__

