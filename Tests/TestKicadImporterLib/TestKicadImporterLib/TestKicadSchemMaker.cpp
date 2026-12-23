#include "BaseLib/ArrayChars.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/TextFile.h"
#include "TestLib/Assert.h"
#include "TestKicadSchemMaker.h"


#define TEST_SCHEMATIC_PART_SPACING	100
#define TEST_SCHEMATIC_PIN_SPACING	10


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static const char* GetTestPinType(const char* szShort)
{
	static const char*	aszTypes[][2] = { { "in", "input" }, { "out", "output" }, { "tri", "tri_state" }, { "bi", "bidirectional" }, { "pas", "passive" }, { "pin", "power_in" }, { "pout", "power_out" }, { "oc", "open_collector" }, { "nc", "no_connect" } };
	size				i;

	for (i = 0; i < sizeof(aszTypes) / sizeof(aszTypes[0]); i++)
	{
		//noinspection HelperBypassed: IsSamePath compares paths; these are names.
		if (StringCompare(aszTypes[i][0], szShort) == 0)
		{
			return aszTypes[i][1];
		}
	}
	AssertTrue(false);
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The words of szText, which AppendTestText then puts in place of each $0,
// $1... of a form.
//
//////////////////////////////////////////////////////////////////////////
static void SplitTestWords(CArrayChars* paszWords, const char* szText)
{
	CChars		szTrimmed;

	szTrimmed.Init(szText);
	szTrimmed.StripWhitespace();
	paszWords->Init();
	szTrimmed.Split(paszWords, ' ');
	szTrimmed.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AppendTestText(CChars* pszText, const char* szForm, CArrayChars* paszWords)
{
	const char*	sz;

	for (sz = szForm; *sz != '\0'; sz++)
	{
		if ((sz[0] == '$') && (sz[1] >= '0') && (sz[1] <= '9'))
		{
			pszText->Append(paszWords->GetText((size)(sz[1] - '0')));
			sz++;
		}
		else
		{
			pszText->Append(*sz);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The label of the net at x, y.  Nothing for "-".
//
//////////////////////////////////////////////////////////////////////////
static void AppendTestLabel(CChars* pszText, const char* szNet, int32 x, int32 y)
{
	const char*	szType;

	//noinspection HelperBypassed: IsSamePath compares paths; these are names.
	if (StringCompare(szNet, "-") == 0)
	{
		return;
	}
	szType = (szNet[0] == '!') ? "global_label" : ((szNet[0] == '>') ? "hierarchical_label" : "label");
	pszText->Append("\t(");
	pszText->Append(szType);
	pszText->Append(" \"");
	//noinspection HelperBypassed: IsSamePath compares paths; these are names.
	pszText->Append((StringCompare(szType, "label") == 0) ? szNet : &szNet[1]);
	pszText->Append("\" (shape passive) (at ");
	pszText->Append(x);
	pszText->Append(' ');
	pszText->Append(y);
	pszText->Append(" 0))\n");
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AppendTestPosition(CChars* pszText, int32 x, int32 y)
{
	pszText->Append(" (at ");
	pszText->Append(x);
	pszText->Append(' ');
	pszText->Append(y);
	pszText->Append(" 0)");
}


//////////////////////////////////////////////////////////////////////////
//
// A part's or a sheet's line: aszPieces are the part and its pins.  A part's
// library symbol is added to pszLibrary, and the rest to pszSheet.
//
//////////////////////////////////////////////////////////////////////////
static void AppendTestPart(CChars* pszLibrary, CChars* pszSheet, CArrayChars* paszPieces, int32 x)
{
	CArrayChars	aszPart;
	CArrayChars	aszPin;
	CArrayChars	aszField;
	bool		bSheet;
	size		i;
	int32		y;

	SplitTestWords(&aszPart, paszPieces->GetText(0));
	//noinspection HelperBypassed: IsSamePath compares paths; these are names.
	bSheet = StringCompare(aszPart.GetText(0), "SHEET") == 0;
	if (bSheet)
	{
		pszSheet->Append("\t(sheet (at ");
		pszSheet->Append(x);
		AppendTestText(pszSheet, " 0) (size 50 90) (uuid \"$1\") (property \"Sheetname\" \"$1\") (property \"Sheetfile\" \"$2\")", &aszPart);
	}
	else
	{
		AppendTestText(pszLibrary, "\t\t(symbol \"T:$0\" (property \"Reference\" \"$0\") (symbol \"$0_1_1\"", &aszPart);
		AppendTestText(pszSheet, "\t(symbol (lib_id \"T:$0\") (unit 1) (uuid \"$0\") (property \"Reference\" \"$0\") (property \"Value\" \"$1\")", &aszPart);
		AppendTestPosition(pszSheet, x, 0);
		for (i = 2; i < aszPart.NumElements(); i++)
		{
			aszField.Init();
			aszPart.Get(i)->Split(&aszField, '=');
			aszField.Get(1)->Replace('+', ' ');
			AppendTestText(pszSheet, " (property \"$0\" \"$1\")", &aszField);
			aszField.Kill();
		}
		pszSheet->Append(")\n");
	}

	for (i = 1; i < paszPieces->NumElements(); i++)
	{
		y = (int32)i * TEST_SCHEMATIC_PIN_SPACING;
		SplitTestWords(&aszPin, paszPieces->GetText(i));
		if (bSheet)
		{
			AppendTestText(pszSheet, " (pin \"$1\" passive", &aszPin);
			AppendTestPosition(pszSheet, x, y);
			pszSheet->Append(")");
		}
		else
		{
			pszLibrary->Append(" (pin ");
			pszLibrary->Append(GetTestPinType(aszPin.GetText(0)));
			AppendTestText(pszLibrary, " line (length 0) (name \"$1\") (number \"$2\")", &aszPin);
			AppendTestPosition(pszLibrary, 0, -y);
			pszLibrary->Append(")");
		}
		aszPin.Kill();
	}
	pszLibrary->Append(bSheet ? "" : "))\n");
	pszSheet->Append(bSheet ? ")\n" : "");

	for (i = 1; i < paszPieces->NumElements(); i++)
	{
		SplitTestWords(&aszPin, paszPieces->GetText(i));
		AssertSize(bSheet ? 3 : 4, aszPin.NumElements());
		AppendTestLabel(pszSheet, aszPin.GetText(aszPin.NumElements() - 1), x, (int32)i * TEST_SCHEMATIC_PIN_SPACING);
		aszPin.Kill();
	}
	aszPart.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void WriteTestSchematic(const char* szFilename, const char* szParts)
{
	CChars		szText;
	CChars		szLibrary;
	CChars		szSheet;
	CChars		szAll;
	CArrayChars	aszLines;
	CArrayChars	aszPieces;
	CTextFile	cFile;
	CFileUtil	cFileUtil;
	size		i;

	szAll.Init(szParts);
	aszLines.Init();
	szAll.SplitLines(&aszLines);
	szLibrary.Init();
	szSheet.Init();
	for (i = 0; i < aszLines.NumElements(); i++)
	{
		if (!aszLines.Get(i)->Empty())
		{
			aszPieces.Init();
			aszLines.Get(i)->Split(&aszPieces, ';');
			AppendTestPart(&szLibrary, &szSheet, &aszPieces, (int32)i * TEST_SCHEMATIC_PART_SPACING);
			aszPieces.Kill();
		}
	}
	szText.Init("(kicad_sch (version 20250114) (generator \"eeschema\") (uuid \"root\") (paper \"A4\")\n\t(lib_symbols\n");
	szText.Append(szLibrary);
	szText.Append("\t)\n");
	szText.Append(szSheet);
	szText.Append(")\n");
	cFileUtil.TouchDir(szFilename, true);
	cFile.Init(szText.Text());
	AssertTrue(cFile.Write(szFilename));
	cFile.Kill();
	szText.Kill();
	szSheet.Kill();
	szLibrary.Kill();
	aszLines.Kill();
	szAll.Kill();
}

