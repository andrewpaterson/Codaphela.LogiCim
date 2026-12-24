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
#ifndef __CIRCUIT_TEST_RUN_H__
#define __CIRCUIT_TEST_RUN_H__
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/Constant.h"
#include "MicroprocessorLib/FixedVoltageConfiguration.h"
#include "MicroprocessorLib/SignalWatch.h"
#include "ComponentView.h"
#include "CircuitTest.h"


class CCircuitView;
class CCircuitViews;
class CPinView;
struct SProjectFile;


//How long a row without a time of its own can take to settle, in nanoseconds: a clock that runs never does.
#define CIRCUIT_TEST_SETTLE_TIME	10000

//How soon after a row begins its pins are at their new levels, in nanoseconds.
#define CIRCUIT_TEST_DRIVE_TIME		1


//Drives a column's pins from outside the circuit, as a tester's sockets do.  It has a supply of its own, and is made in
//the simulation without being any view's.  A column of a part that a person works or reads has that instead of pins
//(CComponentView::NumPanelBits), and works or reads it.
struct SCircuitTestDriver
{
	CArrayTemplatePtr<CPinView>	apcPins;
	CComponentView*				pcPanel;  //NULL for pins.
	CCircuitComponent*			pcPanelPart;
	uint64						uiPanelDrawn;  //As it was before the test.
	CViewPath*					pcViewPath;  //Of the circuit they're in, the test's own or one inside it.
	CFixedVoltageConfiguration	cLevels;
	CConstant*					pcConstant;
	CArrayCircuitComponentPtr	apcSupplies;
	uint64						uiValue;
	bool						bDriving;

	void		Init(SCircuitTestColumn* psColumn);
	void		Kill(CCircuitSimulation* pcSimulation);

	size		NumBits(void);
	bool		CanBe(ECircuitTestCell eCell);
	void		Drive(CTimeline* pcTimeline, uint64 uiNewValue);
	bool		IsChange(SCircuitTestCell* psCell);
	void		LetGo(CTimeline* pcTimeline);
	void		Read(CCircuitSimulation* pcSimulation, STraceValue* asValues);
	bool		IsFloating(CCircuitSimulation* pcSimulation);
	CTrace*		GetTrace(size uiPin, CCircuitSimulation* pcSimulation);
};


enum ECircuitTestResult
{
	CTRS_NotRun,
	CTRS_Passed,
	CTRS_Failed,
};


//What was read of a column in a row, as a cell would say it: 0 or 1 or a bus's value in hex, Z if nothing drives it, and
//? between the levels.  It's empty if the cell looks at nothing.
struct SCircuitTestRead
{
	CChars	szRead;
	bool	bWrong;

	void	Kill(void);
};


struct SCircuitTestRowResult
{
	ECircuitTestResult					eResult;
	int64								iStarted;  //When, -1 until it has.
	bool								bUnsettled;  //It was still changing after CIRCUIT_TEST_SETTLE_TIME, and has no time of its own.
	CArrayTemplate<SCircuitTestRead>	asReads;

	void	Init(size uiColumns);
	void	Kill(void);
};


enum ECircuitTestPhase
{
	CTP_PoweringUp,
	CTP_Settling,  //After it, before the first row.
	CTP_Driven,
	CTP_ClockChanged,
	CTP_ClockBack,
};


//Runs a test on a simulation that has just been made of its circuit.  The table begins once the circuit has powered up
//and settled.  A row drives its pins, then changes its clocks, if it has any, and changes them back, and then looks at
//the pins; the circuit settles after each, or has a third of the row's time.  It stops after a row with the circuit as it
//is then.
//
//The test's parts are changed (SCircuitTestPart) as the run is made, before anything has powered up.
//
//Its circuit's signals are watched (CSignalWatch) from when the first row's pins are driven and settled: before that
//every input floats, and what the chips do is no sign of a fault.
//
//It's run a few events at a time (Step), so whoever shows the circuit can draw it between.  It's killed before the
//simulation is, and takes its drivers off the pins.
//Design page: Docs/logicim/design.md
class CCircuitTestRun
{
protected:
	SCircuitTest							msTest;
	CCircuitSimulation*						mpcSimulation;
	CViewPath*								mpcViewPath;
	CArrayTemplatePtr<SCircuitTestDriver>	mapsDrivers;
	CArrayTemplate<SCircuitTestRowResult>	masResults;
	CChars									mszError;
	ECircuitTestPhase						mePhase;
	bool									mbSettled;  //As the last phase ended, rather than when its time was up.
	int64									miPhaseStart;
	size									muiRow;  //The next to be checked.
	size									muiRowsWanted;
	CSignalWatch							mcWatch;

public:
	void					Init(SCircuitTest* psTest, CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation);
	void					Kill(void);

	bool					CanRun(void) const;
	const char*				GetError(void) const;
	void					RunTo(size uiRows);
	bool					Step(size uiEvents);
	void					RunAll(void);

	SCircuitTest*			GetTest(void);
	size					NumRowsRun(void) const;
	SCircuitTestRowResult*	GetResult(size uiRow);
	ECircuitTestResult		GetResult(void);
	bool					IsRunning(void) const;
	void					AppendWrong(CChars* pszDest, size uiRow);
	CSignalWatch*			GetSignalWatch(void);
	CCircuitSimulation*		GetSimulation(void) const;
	CViewPath*				GetViewPath(void) const;
	size					GetRowAt(int64 iTime);

protected:
	void					CheckTest(CCircuitView* pcCircuit);
	void					ChangeParts(CCircuitView* pcCircuit, CArrayChars* paszErrors);
	void					CheckCells(CArrayChars* paszErrors);
	int64					GetPhaseTime(void);
	int64					GetCurvesEnd(int64 iLatest);
	bool					RunPhase(size* puiEvents);
	bool					IsLeftToRun(void);
	void					EndPhase(void);
	void					BeginRow(void);
	void					StartWatch(void);
	void					ChangeClocks(void);
	bool					HasClocks(void);
	void					CheckRow(void);
	void					CheckColumn(size uiColumn);
	SCircuitTestDriver*		ParseCell(size uiRow, size uiColumn, SCircuitTestCell* psCell);
};


bool	CheckCircuitTestPins(CCircuitView* pcCircuit, const char* szPins, CChars* pszReason);
size	GetCircuitTestWidth(CCircuitView* pcCircuit, const char* szPins);
void	AddCircuitTestColumns(SCircuitTest* psTest, CCircuitView* pcCircuit);
void	GetCircuitTestParts(CCircuitView* pcCircuit, CArrayChars* paszPaths, CArrayInt* paiChanges);
void	GetTestsGone(CCircuitViews* pcCircuits, SProjectFile* psFile, CArrayChars* paszGone);


#endif // __CIRCUIT_TEST_RUN_H__

