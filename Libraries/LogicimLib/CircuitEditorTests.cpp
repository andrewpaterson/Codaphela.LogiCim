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
#include "BaseLib/PointerFunctions.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "CircuitTestRun.h"
#include "CircuitEditor.h"


//////////////////////////////////////////////////////////////////////////
//
// Puts a copy of the test in the file, in place of the one of its name: a
// change undo takes back, and Save writes the file.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::SetTest(SProjectFile* psFile, SCircuitTest* psTest)
{
	DiscardEdit();
	EndTest();
	psFile->cTests.Set(psTest);
	PushUndo(false);
}


//////////////////////////////////////////////////////////////////////////
//
// A change, if the file has a test of the name.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::RemoveTest(SProjectFile* psFile, const char* szName)
{
	DiscardEdit();
	EndTest();
	if (psFile->cTests.Remove(szName))
	{
		PushUndo(false);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A change.  False if there's no such test, or the file has one of the new
// name.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::RenameTest(SProjectFile* psFile, const char* szName, const char* szNewName)
{
	DiscardEdit();
	EndTest();
	if (!psFile->cTests.Rename(szName, szNewName))
	{
		return false;
	}
	PushUndo(false);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Edits the test's circuit and simulates it afresh with the test on it,
// which has run no rows yet: its GetError says if it can't.  False if the
// file has no such test, or no such circuit.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitEditor::StartTest(SProjectFile* psFile, const char* szName)
{
	SCircuitTest*	psTest;
	CCircuitView*	pcCircuit;

	psTest = psFile->cTests.FindTest(szName);
	pcCircuit = (psTest != NULL) ? mpcCircuits->Get(psFile, psTest->szCircuit.Text()) : NULL;
	if ((pcCircuit == NULL) || !Simulate(pcCircuit->GetKey()))
	{
		return false;
	}
	mpcTestRun = NewMalloc<CCircuitTestRun>();
	mpcTestRun->Init(psTest, pcCircuit, GetViewPath(), &mpSimulation);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The simulation goes on without the test's drivers.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitEditor::EndTest(void)
{
	SafeKill(mpcTestRun);
}


CCircuitTestRun* CCircuitEditor::GetTestRun(void) const { return mpcTestRun; }
