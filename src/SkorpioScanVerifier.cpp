// SkorpioScanVerifier.cpp : Entry point
//
// SkorpioScanVerifier - Barcode Scan & Compare Tool
// Target: Datalogic Skorpio X3 (Windows CE 6 / WEC7)
//
// Author:  Corey Nguyen
// Version: 1.3
//
// A two-scan barcode verification tool for SMT manufacturing.
// Scans two barcodes, parses multiple formats, compares part numbers,
// and logs results to CSV with network flush capability.
//
// Based on the Datalogic DecodeTestEvent SDK sample.
// AI-assisted development (GPT-4, Claude).
//

#include "stdafx.h"
#include "MainDlg.h"

CComModule _Module;

CMainDlg mainDlg;

int WINAPI WinMain(	HINSTANCE hInstance,
					HINSTANCE /*hPrevInstance*/,
					LPTSTR    /*lpCmdLine*/,
					int       /*nCmdShow*/)
{
	_Module.Init(NULL, hInstance);

	mainDlg.DoModal();

	_Module.Term();
	return 0;
}
