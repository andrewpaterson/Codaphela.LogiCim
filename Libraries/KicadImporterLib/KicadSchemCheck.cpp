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
#include "BaseLib/HashMapString.h"
#include "BaseLib/PointerFunctions.h"
#include "KicadSchemDriverCheck.h"
#include "KicadSchemLevelCheck.h"
#include "KicadSchemNameCheck.h"
#include "KicadSchemPinoutCheck.h"
#include "KicadSchemSupplyCheck.h"
#include "KicadSchemCheck.h"


//////////////////////////////////////////////////////////////////////////
//
// Every check of the wiring, each fault it finds added to pcFaults.  The 74
// series' levels aren't known if pcFamilies is NULL.
//
//////////////////////////////////////////////////////////////////////////
void CheckKicadSchemDesign(CKicadSchemDesign* pcDesign, CFamilyVoltageConfigurationStore* pcFamilies, CKicadSchemFaults* pcFaults)
{
	CKicadSchemSupplyCheck	cSupplies;
	CKicadSchemDriverCheck	cDrivers;
	CKicadSchemNameCheck	cNames;
	CKicadSchemLevelCheck	cLevels;
	CKicadSchemPinoutCheck	cPinouts;

	pcFaults->StartDesign(pcDesign);
	cSupplies.Init(pcDesign, pcFaults);
	cSupplies.Check();
	cDrivers.Init(pcDesign, &cSupplies, pcFaults);
	cDrivers.Check();
	cNames.Init(pcDesign, &cSupplies, pcFaults);
	cNames.Check();
	cLevels.Init(pcDesign, &cSupplies, &cDrivers, pcFamilies, pcFaults);
	cLevels.Check();
	cPinouts.Init(pcDesign, pcFaults);
	cPinouts.Check();
	cPinouts.Kill();
	cLevels.Kill();
	cNames.Kill();
	cDrivers.Kill();
	cSupplies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Checks each machine, and each schematic, by its full path, that none of the
// others draws and no machine has, with all that it draws: a board alone would
// lack what it's given where it's used.  The faults are sorted.  False if one
// couldn't be read, its path added to paszNotRead; the others are checked.
//
//////////////////////////////////////////////////////////////////////////
bool CheckKicadSchematics(CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CKicadSchemReads* pcReads, CFamilyVoltageConfigurationStore* pcFamilies, CKicadSchemFaults* pcFaults, CArrayChars* paszNotRead)
{
	CArrayTemplatePtr<CKicadSchemDesign>	apcDesigns;
	CKicadSchemDesign*						pcDesign;
	CHashMapString<bool>					mcDrawn;
	const char*								szName;
	bool									bMachine;
	size									i;
	size									j;

	apcDesigns.Init();
	mcDrawn.Init();
	for (i = 0; i < pasMachines->NumElements() + paszSchematics->NumElements(); i++)
	{
		pcDesign = NewMalloc<CKicadSchemDesign>();
		pcDesign->Init(pcReads);
		apcDesigns.Add(pcDesign);
		bMachine = i < pasMachines->NumElements();
		szName = bMachine ? pasMachines->Get(i)->szFile.Text() : paszSchematics->GetText(i - pasMachines->NumElements());
		if (bMachine ? !pcDesign->Build(pasMachines->Get(i)) : !pcDesign->Build(szName))
		{
			paszNotRead->Add(szName);
		}
		for (j = 1; j < pcDesign->NumPlaces(); j++)
		{
			*mcDrawn.Put(pcDesign->GetPlace(j)->GetSchematic()) = true;
		}
	}
	for (i = 0; i < apcDesigns.NumElements(); i++)
	{
		pcDesign = apcDesigns.GetPtr(i);
		if ((pcDesign->NumPlaces() > 0) && (mcDrawn.Get(pcDesign->GetSchematic()) == NULL))
		{
			CheckKicadSchemDesign(pcDesign, pcFamilies, pcFaults);
		}
		pcDesign->Kill();
		free(pcDesign);
	}
	mcDrawn.Kill();
	apcDesigns.Kill();
	pcFaults->Sort();
	return paszNotRead->NumElements() == 0;
}

