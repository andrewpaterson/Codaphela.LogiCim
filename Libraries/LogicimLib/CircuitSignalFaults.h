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
#include "BaseLib/HashMapString.h"


//The shortest fight of two outputs that is a fault, in nanoseconds: shorter ones are a bus changing hands.
#define CIRCUIT_SIGNAL_SHORTEST_FIGHT	1


class CCircuitTestRun;
class CPort;
class CViewPath;


//What a circuit's signals can do as a test runs that its pins may not show (see CSignalWatch).
enum ECircuitSignalFault
{
	CSF_Fight,  //Two outputs drive a net to different levels.
	CSF_Floating,  //A chip's clock, enable or reset that nothing drives.
	CSF_FloatingTaken,  //An input that nothing drives as a clock takes it in.
	CSF_Setup,  //An input that changes too soon before its clock,
	CSF_Hold,  //or after it.
	CSF_Steady,  //An address that changes during a write.
	CSF_Pulse,  //A clock, enable or reset that is high or low for too short a time.
	CSF_NotReset,  //A flip-flop, or what reaches a clock, enable or reset, that is still as it powered up after a reset.
	CSF_PowerUpData,  //No fault, but other data that is (NumUnchecked).
	CSF_NoTimes,  //No fault, but a chip that takes inputs in whose datasheet's times aren't known (NumUnchecked).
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
	CChars				szSchematic;  //That the circuit tested was converted from, or its LogiCim file if it wasn't.
	SCircuitSignalPin	sPin;
	SCircuitSignalPin	sOther;  //What it fights, the clock that takes it in, or the control it reaches.  A supply has no pin.
	float32				fOhms;  //Between the two, of the resistors their chips have in series (CLogicPort::SetSeriesResistance).
	CArrayChars			aszPins;  //The ports that have it, each once.
	CChars				szPart;  //The chip's part number, of one whose times aren't known.
	int64				iLongest;  //Not of one taken in.  Of one too short, by how much.
	int64				iNeeded;  //Of one too short.
	bool				bRising;  //The way its clock went, or its pulse ended.
	bool				bAssumed;  //It rests on a time that is only assumed (CLogicPort::SetLetGoAssumed).
	CChars				szTest;  //Where it was longest.
	size				uiRow;

	void	Init(ECircuitSignalFault eFault, const char* szSchematic);
	void	Kill(void);
	bool	IsTiming(void) const;
	bool	IsSame(SCircuitSignalFault* psFault);
};


//A chip of a circuit tested, by the schematic its circuit was converted from.
struct SCircuitSignalChip
{
	CChars	szSchematic;
	CChars	szPart;
	bool	bSwitched;  //An output of its changed in one of the tests, in any of the places its circuit is.

	void	Init(const char* szTheSchematic, const char* szThePart);
	void	Kill(void);
};


//The faults of the circuits' signals that tests find, those of two chips as one however many of their pins have it and
//however many tests find it.  Those too close together are one where they need the same time of the same clock.
//
//What couldn't be told is kept apart (NumUnchecked): a chip whose times aren't known, and inputs that only come too close
//when a test drives several of the circuit's at once.  So is data that a reset leaves as it powered up, as whether that
//matters depends on what it is for.
//
//A chip that no test has change an output has shown none of its faults, so the circuits' chips are kept too (GetChip).
class CCircuitSignalFaults
{
protected:
	CArrayTemplatePtr<SCircuitSignalFault>	mapsFaults;
	CArrayTemplatePtr<SCircuitSignalFault>	mapsUnchecked;
	CHashMapString<SCircuitSignalChip>		mcChips;  //By schematic and part.

public:
	void					Init(void);
	void					Kill(void);

	void					Add(CCircuitTestRun* pcRun, const char* szSchematic);
	size					NumFaults(void) const;
	SCircuitSignalFault*	GetFault(size uiIndex);
	size					NumUnchecked(void) const;
	SCircuitSignalFault*	GetUnchecked(size uiIndex);
	void					AddChip(const char* szSchematic, const char* szPart, bool bSwitched);
	size					NumChips(void) const;
	SCircuitSignalChip*		GetChip(size uiIndex);
	void					AddPowerUp(CCircuitTestRun* pcRun, const char* szSchematic, CPort* pcPort, CPort* pcControl, bool bFault);

protected:
	void					AddTimings(CCircuitTestRun* pcRun, const char* szSchematic);
	void					AddChips(CCircuitTestRun* pcRun, CViewPath* pcPath);
	void					Add(CArrayTemplatePtr<SCircuitSignalFault>* papsFaults, CCircuitTestRun* pcRun, SCircuitSignalFault* psFault, CPort* pcPort, CPort* pcOther, int64 iAt);
};


#endif // __CIRCUIT_SIGNAL_FAULTS_H__

