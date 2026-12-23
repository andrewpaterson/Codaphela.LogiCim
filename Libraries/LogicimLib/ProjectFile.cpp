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
#include <stdlib.h>
#include "BaseLib/FileUtil.h"
#include "BaseLib/FNVHash.h"
#include "BaseLib/StringHelper.h"
#include "ProjectFile.h"


//////////////////////////////////////////////////////////////////////////
//
// The file at szFullPath, or the project's own if it's empty, with no
// circuits yet.
//
//////////////////////////////////////////////////////////////////////////
void SProjectFile::Init(const char* szFullPath)
{
	szPath.Init(szFullPath);
	pcMain = NULL;
	aszIncludes.Init();
	ePowerUpState = PUS_Zero;
	uiPowerUpSeed = 1;
	bMissing = false;
	uiContents = 0;
	uiCircuits = 0;
	sSource.Init();
	cMarks.Init();
	cTests.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SProjectFile::Kill(void)
{
	cTests.Kill();
	cMarks.Kill();
	sSource.Kill();
	aszIncludes.Kill();
	pcMain = NULL;
	szPath.Kill();
}


bool SProjectFile::IsOwn(void) { return szPath.Empty(); }


//////////////////////////////////////////////////////////////////////////
//
// Its file's name without its folder, "Audio Clock.xml"; nothing for the
// project's own.
//
//////////////////////////////////////////////////////////////////////////
void SProjectFile::AppendName(CChars* pszDest)
{
	pszDest->Append(FindPathFileName(szPath.Text()));
}


//////////////////////////////////////////////////////////////////////////
//
// The file's full path into pszDest, which this initialises: empty for an
// empty name.
//
//////////////////////////////////////////////////////////////////////////
void GetFullPath(CChars* pszDest, const char* szFilename)
{
	CFileUtil	cFileUtil;

	pszDest->Init(szFilename);
	if (!pszDest->Empty())
	{
		cFileUtil.FixSeparators(pszDest);
		cFileUtil.FullPath(pszDest);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether two full paths are of one file, as the system compares names.
//
//////////////////////////////////////////////////////////////////////////
bool IsSamePath(const char* szPath1, const char* szPath2)
{
#ifdef _WIN32
	return StringInsensitiveCompare(szPath1, szPath2) == 0;
#else
	return StringCompare(szPath1, szPath2) == 0;
#endif // _WIN32
}


//////////////////////////////////////////////////////////////////////////
//
// The full path of the folder the file is in, into pszDest, which this
// initialises.
//
//////////////////////////////////////////////////////////////////////////
void GetFileDirectory(CChars* pszDest, const char* szFilename)
{
	CFileUtil	cFileUtil;

	GetFullPath(pszDest, szFilename);
	cFileUtil.RemoveLastFromPath(pszDest);
}


//////////////////////////////////////////////////////////////////////////
//
// A file's path as it's saved in a file in the folder szDirectory:
// relative to it, with slashes, which every system reads.  Or, with
// bRelative false, in full again; one that is in full already stays as
// it is.
//
//////////////////////////////////////////////////////////////////////////
void ChangeFilePath(CChars* pszPath, const char* szDirectory, bool bRelative)
{
	CFileUtil	cFileUtil;
	CChars		szFull;

	if (pszPath->Empty())
	{
		return;
	}
	if (bRelative)
	{
		cFileUtil.RelativePath(pszPath, szDirectory);
		pszPath->Replace('\\', '/');
		return;
	}
	cFileUtil.FixSeparators(pszPath);
	if (!cFileUtil.IsAbsolutePath(pszPath->Text()))
	{
		szFull.Init(szDirectory);
		cFileUtil.AppendToPath(&szFull, pszPath->Text());
		cFileUtil.FullPath(&szFull);
		pszPath->Set(&szFull);
		szFull.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A hash of the file's bytes, to tell whether it has changed.  0 if it
// can't be read.
//
//////////////////////////////////////////////////////////////////////////
uint64 HashFileContents(const char* szFilename)
{
	CFileUtil	cFileUtil;
	void*		pvContents;
	size		uiSize;
	uint64		uiHash;

	if (!cFileUtil.Exists(szFilename))
	{
		return 0;
	}
	pvContents = cFileUtil.ReadAll(szFilename, &uiSize);
	if (pvContents == NULL)
	{
		return 0;
	}
	uiHash = FNVHash64(pvContents, uiSize);
	free(pvContents);
	return uiHash;
}

