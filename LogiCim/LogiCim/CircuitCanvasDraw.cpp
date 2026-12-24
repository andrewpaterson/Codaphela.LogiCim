/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogiCim

Codaphela LogiCim is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogiCim is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Codaphela LogiCim.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include "StandardLib/ClassDefines.h"
#include "WindowLib/Canvas.h"
#include "LogicimLib/CircuitPainter.h"
#include "LogicimCircuit.h"
#include "LogicimLib/CircuitEditor.h"
#include "CircuitCanvasDraw.h"


//////////////////////////////////////////////////////////////////////////
//
// The circuit isn't owned; it must outlive the draw.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::Init(CLogicimCircuit* pcCircuit)
{
	PreInit();
	CCanvasDraw::Init();
	mpcCircuit = pcCircuit;
	mpcPreview = NULL;
	OTMallocHeld<CGeometryMap>(mpMap);
	OTMallocHeld<CSpriteMap>(mpSprites);
	OTMallocHeld<CComponentSpriteCache>(mpSpriteCache);
	OTMallocHeld<CCircuitGrid>(mpGrid);
	mpDestImage = NULL;
	mcViewport.Init(0, 0);
	mbGrid = true;
	mbPreviewOnly = false;
	msOwnPlace.Init();
	mbOwnPlace = false;
	mbFitWhenDrawn = false;
	memset(&msFitBox, 0, sizeof(msFitBox));
	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::Class(void)
{
	CCanvasDraw::Class();
	U_Pointer(mpcCircuit);
	U_Pointer(mpcPreview);
	U_Bool(mbPreviewOnly);
	M_Pointer(mpMap);
	M_Pointer(mpSprites);
	M_Pointer(mpSpriteCache);
	M_Pointer(mpGrid);
	M_Pointer(mpDestImage);
	U_Unknown(CCircuitViewport, mcViewport);
	U_Bool(mbGrid);
	U_Unknown(SCircuitPlace, msOwnPlace);
	U_Bool(mbOwnPlace);
	U_Data(SFloat64Bounds, msFitBox);
	U_Bool(mbFitWhenDrawn);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::Free(void)
{
	msOwnPlace.Kill();
	mcViewport.Kill();
	CCanvasDraw::Free();
}


//////////////////////////////////////////////////////////////////////////
//
// The painter writes every pixel of the canvas, so it paints into the
// canvas's own pixels (BeginPixels) when the native canvas holds all of
// the canvas and all of it may be drawn.  Otherwise it paints into an
// image of its own the size of the canvas, which is then drawn on.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitCanvasDraw::Draw(Ptr<CCanvas> pCanvas)
{
	SInt32Vec2			sSize;
	Ptr<CImage>			pImage;
	CCircuitPainter		cPainter;
	CCircuitColours*	pcColours;
	bool				bResult;
	CCircuitView*		pcOwn;
	CViewPath*			pcViewPath;
	CCircuitSimulation*	pcSimulation;
	CInt32Rect			cArea;
	bool				bLent;

	if (!pCanvas->IsValid())
	{
		return true;
	}

	//The painter draws the whole canvas, so a native canvas holding only part of it, or only part of which may be drawn, is
	//drawn through an image of its own.
	sSize = pCanvas->GetActualSize();
	pImage = NULL;
	bLent = false;
	if ((pCanvas->GetNativeOrigin().x == 0) && (pCanvas->GetNativeOrigin().y == 0) && (pCanvas->GetNativeSize().x == sSize.x) && (pCanvas->GetNativeSize().y == sSize.y))
	{
		pImage = pCanvas->BeginPixels(&cArea);
		bLent = pImage.IsNotNull();
		if (bLent && ((cArea.GetLeft() != 0) || (cArea.GetTop() != 0) || (cArea.GetRight() != sSize.x) || (cArea.GetBottom() != sSize.y)))
		{
			pCanvas->EndPixels();
			pImage = NULL;
			bLent = false;
		}
	}
	if (pImage.IsNull())
	{
		if (mpDestImage.IsNull() || (mpDestImage->GetWidth() != (uint32)sSize.x) || (mpDestImage->GetHeight() != (uint32)sSize.y) ||
			(mpDestImage->GetColourFormat() != pCanvas->GetColourFormat()) || (mpDestImage->GetAlphaBits() != pCanvas->GetAlphaBits()))
		{
			OTMallocHeld<CImage>(mpDestImage, sSize.x, sSize.y, pCanvas->GetColourFormat(), pCanvas->GetColourOrder(), pCanvas->GetColourBits(), pCanvas->GetAlphaBits());
		}
		pImage = mpDestImage;
	}
	else
	{
		mpDestImage = NULL;
	}

	pcColours = mpcCircuit->GetColours();
	if (mpcPreview != NULL)
	{
		cPainter.InitImage(pImage, &mcViewport, &mpMap, &mpSprites, pcColours, mpcCircuit->GetFonts(), NULL, NULL);
		FitPreview(sSize);
		mpcPreview->Paint(&cPainter);
	}
	else if (mbPreviewOnly)
	{
		//Nothing previewed (a library's row is chosen): only the background.
		cPainter.InitImage(pImage, &mcViewport, &mpMap, &mpSprites, pcColours, mpcCircuit->GetFonts(), NULL, NULL);
		cPainter.PaintBackground();
	}
	else
	{
		//The grid's tiles cover the canvas, background and all, so nothing is drawn under them.
		pcViewPath = NULL;
		pcSimulation = NULL;
		pcOwn = mbOwnPlace ? FindOwnPlace(&pcViewPath, &pcSimulation) : NULL;
		if (!mbOwnPlace)
		{
			pcViewPath = mpcCircuit->GetEditor()->GetViewPath();
			pcSimulation = mpcCircuit->GetEditor()->GetSimulation();
		}
		cPainter.InitImage(pImage, &mcViewport, &mpMap, &mpSprites, pcColours, mpcCircuit->GetFonts(), pcViewPath, pcSimulation, false);
		if (mbFitWhenDrawn)
		{
			mbFitWhenDrawn = false;
			ZoomToFit(&msFitBox);
		}
		mpSpriteCache->BeginFrame();
		cPainter.SetSpriteCache(&mpSpriteCache);
		if (!mbGrid || !mpGrid->Paint(&cPainter))
		{
			cPainter.PaintBackground();
		}
		if (!mbOwnPlace)
		{
			mpcCircuit->GetEditor()->Paint(&cPainter);
		}
		else if (pcOwn != NULL)
		{
			pcOwn->Paint(&cPainter);
		}
	}
	bResult = cPainter.BlitImage();
	cPainter.Kill();
	pImage = NULL;
	if (bLent)
	{
		pCanvas->EndPixels();
	}
	else if (mpDestImage.IsNotNull())
	{
		pCanvas->DrawImage(0, 0, mpDestImage);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's zoom goes from 0.2 to 6.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::SetZoom(float32 fZoom)
{
	mcViewport.SetZoom(fZoom);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
float32 CCircuitCanvasDraw::GetZoom(void) const { return (float32)mcViewport.GetZoom(); }
void CCircuitCanvasDraw::SetGrid(bool bGrid) { mbGrid = bGrid; }
bool CCircuitCanvasDraw::IsGrid(void) const { return mbGrid; }
float32 CCircuitCanvasDraw::GetGridSpacing(void) const { return (float32)mcViewport.GetPixelsPerGrid(); }
CCircuitViewport* CCircuitCanvasDraw::GetViewport(void) { return &mcViewport; }
void CCircuitCanvasDraw::SetPreview(CComponentView* pcPreview) { mpcPreview = pcPreview; }
void CCircuitCanvasDraw::SetPreviewOnly(bool bPreviewOnly) { mbPreviewOnly = bPreviewOnly; }


//////////////////////////////////////////////////////////////////////////
//
// Zooms (no further in than 4 and no further out than 0.2) and scrolls so
// the preview's box, two grid units bigger each way, fills the canvas.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::FitPreview(SInt32Vec2 sSize)
{
	SFloat64Bounds	sBox;

	if (!mpcPreview->GetBoundingBox(&sBox))
	{
		sBox.Init(SFloat64Vec2(-1, -1), SFloat64Vec2(1, 1));
	}
	mcViewport.SetSize(sSize.x, sSize.y);
	mcViewport.ZoomToFit(&sBox, 2, 4);
}


//////////////////////////////////////////////////////////////////////////
//
// Zooms keeping the grid point in the middle of the canvas where it is.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::ZoomAroundCentre(float32 fZoom)
{
	SInt32Vec2	sSize;

	sSize = mcViewport.GetSize();
	mcViewport.ZoomAround(sSize.x / 2.0, sSize.y / 2.0, fZoom);
}


//////////////////////////////////////////////////////////////////////////
//
// Zooms (no further in than the most) and scrolls so the grid box, one
// grid unit bigger each way, fills the canvas.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::ZoomToFit(SFloat64Bounds* psBox)
{
	if ((mcViewport.GetSize().x <= 0) || (mcViewport.GetSize().y <= 0))
	{
		msFitBox = *psBox;
		mbFitWhenDrawn = true;
		return;
	}
	mcViewport.ZoomToFit(psBox, 1, CIRCUIT_MAXIMUM_ZOOM);
}


//////////////////////////////////////////////////////////////////////////
//
// The draw shows psPlace (copied), as a tab that isn't the one edited
// does; NULL shows the editor again.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitCanvasDraw::SetOwnPlace(SCircuitPlace* psPlace)
{
	mbOwnPlace = (psPlace != NULL);
	if (mbOwnPlace)
	{
		msOwnPlace.Copy(psPlace);
	}
}


SCircuitPlace* CCircuitCanvasDraw::GetOwnPlace(void) { return mbOwnPlace ? &msOwnPlace : NULL; }


//////////////////////////////////////////////////////////////////////////
//
// The circuit at the end of the draw's own place, with the simulation's
// view path into it if it's in the circuit simulated (NULL, and no
// simulation, if it isn't).  NULL if the place is gone.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CCircuitCanvasDraw::FindOwnPlace(CViewPath** ppcViewPath, CCircuitSimulation** ppcSimulation)
{
	CCircuitEditor*							pcEditor;
	CCircuitView*							pcTop;
	CCircuitView*							pcCircuit;
	CArrayTemplatePtr<CCircuitInstanceView>	apcPath;

	*ppcViewPath = NULL;
	*ppcSimulation = NULL;
	pcEditor = mpcCircuit->GetEditor();
	pcTop = (pcEditor->GetCircuits() != NULL) ? pcEditor->GetCircuits()->Get(msOwnPlace.szCircuit.Text()) : NULL;
	if (pcTop == NULL)
	{
		return NULL;
	}
	apcPath.Init();
	pcCircuit = msOwnPlace.szPath.Empty() ? pcTop : FindInstancePath(pcTop, msOwnPlace.szPath.Text(), &apcPath);
	apcPath.Kill();
	if ((pcCircuit != NULL) && (pcTop == pcEditor->GetTopCircuit()))
	{
		*ppcViewPath = pcEditor->GetInstanceViewPath(msOwnPlace.szPath.Text());
		*ppcSimulation = (*ppcViewPath != NULL) ? pcEditor->GetSimulation() : NULL;
	}
	return pcCircuit;
}

