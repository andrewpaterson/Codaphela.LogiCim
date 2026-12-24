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
#include <string.h>
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/PartTimes.h"
#include "MemoryParts.h"


//From each part's datasheet (HCP65/Datasheets).  A flash has no time for its outputs to go off for a write, and has its
//output enable's.
static SMemoryPart gasMemoryParts[] =
{
	{ "SST39VF010-70",		"128K x 8 Flash",	true,	17,	70,	70,	35,		25,	25,	25,		{ 0, 30, 40, 40, PART_NO_TIME },	"SST39" },
	{ "SST39LF040-55",		"512K x 8 Flash",	true,	19,	55,	55,	30,		15,	15,	15,		{ 0, 30, 40, 40, PART_NO_TIME },	"SST39" },
	{ "IS61C256AL-10",		"32K x 8 SRAM",		false,	15,	10,	10,	6,		5,	5,	6,		{ 9, PART_NO_TIME, 7, 8, 9 },	"IS61C256AL" },
	{ "IS61C256AL-12",		"32K x 8 SRAM",		false,	15,	12,	12,	6,		7,	6,	6,		{ 10, PART_NO_TIME, 7, 8, 9 },	"IS61C256AL" },
	{ "IS61WV5128FBLL-8",	"512K x 8 SRAM",	false,	19,	8,	8,	4.5,	3,	3,	3.5,	{ 6.5f, PART_NO_TIME, 5, 6.5f, 8 },	"IS61WV" },
	{ "IS61WV5128FBLL-10",	"512K x 8 SRAM",	false,	19,	10,	10,	6,		5,	5,	4,		{ 8, PART_NO_TIME, 6, 8, 10 },	"IS61WV" },
	{ "IS61WV5128FBLL-12",	"512K x 8 SRAM",	false,	19,	12,	12,	7,		6,	6,	5,		{ 9, PART_NO_TIME, 7, 9, 12 },	"IS61WV" },
	{ "IS61WV20488FBLL-8",	"2M x 8 SRAM",		false,	21,	8,	8,	5.5,	4,	4,	3.5,	{ 6.5f, PART_NO_TIME, 5, 6.5f, 8 },	"IS61WV" },
	{ "IS61WV20488FBLL-10",	"2M x 8 SRAM",		false,	21,	10,	10,	6,		5,	5,	4,		{ 8, PART_NO_TIME, 6, 8, 10 },	"IS61WV" },
	{ "IS61WV20488FBLL-20",	"2M x 8 SRAM",		false,	21,	20,	20,	8,		8,	8,	9,		{ 12, PART_NO_TIME, 9, 12, 17 },	"IS61WV" },
	{ "AS7C34096A-8",		"512K x 8 SRAM",	false,	19,	8,	8,	4.5,	3,	3,	3,		{ 6.5f, PART_NO_TIME, 5, 6.5f, 6.5f },	"AS7C34096A" },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size NumMemoryParts(void) { return sizeof(gasMemoryParts) / sizeof(SMemoryPart); }
SMemoryPart* GetMemoryPart(size uiIndex) { return (uiIndex < NumMemoryParts()) ? &gasMemoryParts[uiIndex] : NULL; }


//////////////////////////////////////////////////////////////////////////
//
// The part a part number is, whatever its temperature and package are
// ("SST39VF010-70-4I-NHE", "IS61C256AL-12TLI"): what comes after the speed
// isn't another digit.  NULL if there's no row.
//
//////////////////////////////////////////////////////////////////////////
SMemoryPart* FindMemoryPart(const char* szPartNumber)
{
	size	i;
	size	uiLength;

	if (StrEmpty(szPartNumber))
	{
		return NULL;
	}
	for (i = 0; i < NumMemoryParts(); i++)
	{
		uiLength = StrLen(gasMemoryParts[i].szPartNumber);
		if ((strncmp(szPartNumber, gasMemoryParts[i].szPartNumber, uiLength) == 0) && ((szPartNumber[uiLength] < '0') || (szPartNumber[uiLength] > '9')))
		{
			return &gasMemoryParts[i];
		}
	}
	return NULL;
}

