// MainDlg.cpp : Implementation of CMainDlg
#include "stdafx.h"
#include <tchar.h>
#include "MainDlg.h"
#include "decodeApi.h"
#include <atlconv.h>
#include <commctrl.h>

// Link coredll library (contains menu functions in WEC7)
#pragma comment(lib, "coredll.lib")
#pragma comment(lib, "commctrl.lib")

/////////////////////////////////////////////////////////////////////////////
// CMainDlg

CMainDlg::CMainDlg()
{
	hDcd = INVALID_HANDLE_VALUE;
	isMatch = -1;
	currentScan = 0;
	
	// Default Options
	m_bAudioEnabled = FALSE;  // OFF by default
	m_bLoggingEnabled = TRUE;
	m_bAutoParse = TRUE;
	m_hWndManualDlg = NULL;
	
	// Session Tracking
	m_strJobName = _T("");
	m_strProdLine = _T("");

	srand(45);
    
    // Initialize Brushes to NULL
    hBrushGreen = NULL;
    hBrushRed = NULL;
    hBrushYellow = NULL;
    hBrushWhite = NULL;
    hBrushLightBlue = NULL;
}

CMainDlg::~CMainDlg()
{
	Cleanup();
}

void CMainDlg::Cleanup()
{
	if (hDcd != INVALID_HANDLE_VALUE)
	{
		DecodeCancelRequest(hDcd, reqID);
		CloseHandle(hDcd);
		hDcd = INVALID_HANDLE_VALUE;
	}
	if (hEvents[READ_EVENT_INDEX] != INVALID_HANDLE_VALUE)
	{
		CloseHandle(hEvents[READ_EVENT_INDEX]);
		hEvents[READ_EVENT_INDEX] = INVALID_HANDLE_VALUE;
	}
	if (hEvents[TIMEOUT_EVENT_INDEX] != INVALID_HANDLE_VALUE)
	{
		CloseHandle(hEvents[TIMEOUT_EVENT_INDEX]);
		hEvents[TIMEOUT_EVENT_INDEX] = INVALID_HANDLE_VALUE;
	}
    
    if (hBrushGreen) DeleteObject(hBrushGreen);
    if (hBrushRed) DeleteObject(hBrushRed);
    if (hBrushYellow) DeleteObject(hBrushYellow);
    if (hBrushWhite) DeleteObject(hBrushWhite);
    if (hBrushLightBlue) DeleteObject(hBrushLightBlue);
}

// --------------------------------------------------------------------------
// SETUP
// --------------------------------------------------------------------------
LRESULT CMainDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    SetWindowText(_T("CCI Verifier 1.3"));

    // Create Color Brushes for result indication
    hBrushGreen = CreateSolidBrush(RGB(0, 255, 0));        // Green for MATCH
    hBrushRed   = CreateSolidBrush(RGB(255, 0, 0));        // Red for MISMATCH
    hBrushYellow = CreateSolidBrush(RGB(255, 255, 0));     // Yellow for WAITING
    hBrushWhite = CreateSolidBrush(RGB(255, 255, 255));    // White for empty edit boxes
    hBrushLightBlue = CreateSolidBrush(RGB(220, 240, 255)); // Light blue for filled boxes

	// --- PROMPT FOR SESSION ---
	CSessionDlg sessionDlg;
	if (sessionDlg.DoModal(m_hWnd) != IDOK) {
		// User cancelled - exit app
		EndDialog(IDCANCEL);
		return 0;
	}
	m_strJobName = sessionDlg.m_strJobName;
	m_strProdLine = sessionDlg.m_strProdLine;
	
	// Update job label
	CString jobLabel;
	jobLabel.Format(_T("Job: %s [%s]"), m_strJobName, m_strProdLine);
	SetDlgItemText(IDC_JOB_LABEL, jobLabel);

	// --- DEVICE INITIALIZATION ---
	DWORD dcdCaps[MAX_DEVICES];
	TCHAR deviceName[DEVICE_NAME_LENGTH];
	int deviceIndex;
	HANDLE hThread;

	if (DecodeEnumDevices(dcdCaps)) {
        for (deviceIndex = 0; deviceIndex < MAX_DEVICES; deviceIndex++) {
            if ((dcdCaps[deviceIndex] & (DCD_CAP_EXISTS | DCD_CAP_BARCODE)) == (DCD_CAP_EXISTS | DCD_CAP_BARCODE))
                break;
        }
        if (deviceIndex < MAX_DEVICES) {
            wsprintf(deviceName, _T("DCD%u:"), deviceIndex+1);
            hDcd = CreateFile(deviceName, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            
            if (hDcd != INVALID_HANDLE_VALUE) {
                hEvents[READ_EVENT_INDEX] = CreateEvent(NULL, FALSE, FALSE, NULL);
                hEvents[TIMEOUT_EVENT_INDEX] = CreateEvent(NULL, FALSE, FALSE, NULL);
                reqID = DecodePostRequestEventEx(hDcd, DCD_POST_COUNT(1) | DCD_POST_RECURRING, hEvents[READ_EVENT_INDEX], hEvents[TIMEOUT_EVENT_INDEX]);
                hThread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)DecodeEventListenerThread, this, 0, NULL);
                CloseHandle(hThread);
            } else {
                MessageBox(_T("Scanner Init Failed"), _T("Error"), MB_OK);
            }
        }
    }
    
    // Initialize display - waiting for first scan
    SetDlgItemText(IDC_SCAN1, _T(""));
    SetDlgItemText(IDC_SCAN2, _T(""));
    SetDlgItemText(IDC_RESULT, _T("Waiting for scan..."));
    isMatch = -1;  // Yellow
    currentScan = 0;
    Invalidate();
    
    return 1;
}

LRESULT CMainDlg::OnDestroy(UINT, WPARAM, LPARAM, BOOL&)
{
    Cleanup();
    return 0;
}

// Paint result box and scan boxes with color coding
LRESULT CMainDlg::OnCtlColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    HDC hdc = (HDC)wParam;
    HWND hwnd = (HWND)lParam;
    
    // Special handling for the result box (IDC_RESULT)
    if (hwnd == GetDlgItem(IDC_RESULT)) {
        SetBkMode(hdc, OPAQUE);
        if (isMatch == 1) {
            // GREEN - MATCH
            SetBkColor(hdc, RGB(0, 255, 0));
            SetTextColor(hdc, RGB(0, 0, 0)); // Black text
            return (LRESULT)hBrushGreen;
        } else if (isMatch == 0) {
            // RED - MISMATCH
            SetBkColor(hdc, RGB(255, 0, 0));
            SetTextColor(hdc, RGB(255, 255, 255)); // White text
            return (LRESULT)hBrushRed;
        } else {
            // YELLOW - WAITING
            SetBkColor(hdc, RGB(255, 255, 0));
            SetTextColor(hdc, RGB(0, 0, 0)); // Black text
            return (LRESULT)hBrushYellow;
        }
    }
    
    bHandled = FALSE;
    return 0;
}

// Paint edit boxes with light color when they contain data
LRESULT CMainDlg::OnCtlColorEdit(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    HDC hdc = (HDC)wParam;
    HWND hwnd = (HWND)lParam;
    
    // Light blue background for scan boxes when they have data
    if (hwnd == GetDlgItem(IDC_SCAN1)) {
        CString text;
        GetDlgItemText(IDC_SCAN1, text.GetBuffer(200), 200);
        text.ReleaseBuffer();
        
        if (!text.IsEmpty()) {
            SetBkColor(hdc, RGB(220, 240, 255)); // Light blue
            SetTextColor(hdc, RGB(0, 0, 0));
            return (LRESULT)hBrushLightBlue;
        }
    } else if (hwnd == GetDlgItem(IDC_SCAN2)) {
        CString text;
        GetDlgItemText(IDC_SCAN2, text.GetBuffer(200), 200);
        text.ReleaseBuffer();
        
        if (!text.IsEmpty()) {
            SetBkColor(hdc, RGB(220, 240, 255)); // Light blue
            SetTextColor(hdc, RGB(0, 0, 0));
            return (LRESULT)hBrushLightBlue;
        }
    }
    
    // Default white background for empty boxes
    SetBkColor(hdc, RGB(255, 255, 255));
    SetTextColor(hdc, RGB(0, 0, 0));
    bHandled = TRUE;
    return (LRESULT)hBrushWhite;
}

// --------------------------------------------------------------------------
// MANUAL ENTRY & ACTIONS
// --------------------------------------------------------------------------
LRESULT CMainDlg::OnClickedManual(WORD, WORD, HWND, BOOL&)
{
    // Create and show manual dialog
    CManualEntryDlg dlg;
    dlg.m_pMainDlg = this;
    
    if (dlg.DoModal(m_hWnd) == IDOK && !dlg.m_strResult.IsEmpty()) {
        // Manual entry is a damaged/broken barcode - log immediately without comparison
        ParsedData brokenData;
        if (m_bAutoParse) {
            brokenData = ParseBarcodeSmart(dlg.m_strResult);
        } else {
            brokenData.Raw = dlg.m_strResult;
            brokenData.CleanPart = dlg.m_strResult;
            brokenData.Type = _T("RAW");
        }
        
        // Log as broken/manual entry with same data for both parts
        if (m_bLoggingEnabled) {
            WriteLogToCSV(brokenData, brokenData, _T("MANUAL_BROKEN"));
        }
        
        // Clear the display
        SetDlgItemText(IDC_SCAN1, _T(""));
        SetDlgItemText(IDC_SCAN2, _T(""));
        SetDlgItemText(IDC_RESULT, _T("Broken code logged"));
        isMatch = -1;  // Yellow
        currentScan = 0;  // Reset state
        
        // Force repaint
        ::InvalidateRect(GetDlgItem(IDC_SCAN1), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_SCAN2), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_RESULT), NULL, TRUE);
        ::UpdateWindow(m_hWnd);
        
        // Show confirmation briefly then reset
        Sleep(1500);
        SetDlgItemText(IDC_RESULT, _T("Waiting for scan..."));
        ::InvalidateRect(GetDlgItem(IDC_RESULT), NULL, TRUE);
    }
    
    return 0;
}

LRESULT CMainDlg::OnExit(WORD, WORD, HWND, BOOL&) { EndDialog(IDOK); return 0; }
LRESULT CMainDlg::OnClickedScan(WORD, WORD, HWND, BOOL&) { DecodeSoftTrigger(hDcd, DCD_BARCODE, 5000); return 0; }

// --------------------------------------------------------------------------
// POPUP MENU HANDLERS
// --------------------------------------------------------------------------
LRESULT CMainDlg::OnMenuButton(WORD, WORD wID, HWND, BOOL&)
{
    // Get button position for popup menu placement
    HWND hwndButton = GetDlgItem(wID);
    RECT rcButton;
    ::GetWindowRect(hwndButton, &rcButton);
    
    // Create and show popup menu
    HMENU hPopupMenu = ::CreatePopupMenu();
    
    if (wID == IDC_BTN_FILE) {
        // File menu items
        ::AppendMenu(hPopupMenu, MF_STRING, ID_OPTS_NEWSESSION, _T("New Session..."));
        ::AppendMenu(hPopupMenu, MF_SEPARATOR, 0, NULL);
        ::AppendMenu(hPopupMenu, MF_STRING, ID_OPTS_VIEWLOG, _T("View Local Log"));
        ::AppendMenu(hPopupMenu, MF_STRING, ID_OPTS_FLUSH, _T("Flush Log to Network"));
        ::AppendMenu(hPopupMenu, MF_SEPARATOR, 0, NULL);
        ::AppendMenu(hPopupMenu, MF_STRING, ID_OPTS_EXIT, _T("Exit"));
    } else if (wID == IDC_BTN_OPTIONS) {
        // Options menu items with checkmarks
        UINT soundFlag = m_bAudioEnabled ? MF_CHECKED : MF_UNCHECKED;
        UINT loggingFlag = m_bLoggingEnabled ? MF_CHECKED : MF_UNCHECKED;
        UINT parseFlag = m_bAutoParse ? MF_CHECKED : MF_UNCHECKED;
        
        ::AppendMenu(hPopupMenu, MF_STRING | soundFlag, ID_OPTS_SOUND, _T("Enable Sound"));
        ::AppendMenu(hPopupMenu, MF_STRING | loggingFlag, ID_OPTS_LOGGING, _T("Enable Logging"));
        ::AppendMenu(hPopupMenu, MF_STRING | parseFlag, ID_OPTS_AUTOPARSE, _T("Auto-Disassemble"));
    }
    
    // Show popup menu at button position (bottom-left of button)
    int cmd = ::TrackPopupMenuEx(hPopupMenu, 
        TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
        rcButton.left, rcButton.bottom, m_hWnd, NULL);
    
    ::DestroyMenu(hPopupMenu);
    
    // Process menu command
    if (cmd > 0) {
        ::SendMessage(m_hWnd, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
    }
    
    return 0;
}

LRESULT CMainDlg::OnToggleSound(WORD, WORD, HWND, BOOL&) { 
    m_bAudioEnabled = !m_bAudioEnabled;
    return 0;
}

LRESULT CMainDlg::OnToggleLogging(WORD, WORD, HWND, BOOL&) { 
    m_bLoggingEnabled = !m_bLoggingEnabled;
    return 0;
}

LRESULT CMainDlg::OnToggleAutoParse(WORD, WORD, HWND, BOOL&) { 
    m_bAutoParse = !m_bAutoParse;
    return 0;
}

LRESULT CMainDlg::OnMenuFlush(WORD, WORD, HWND, BOOL&) { 
    FlushLogToNetwork();
    return 0;
}

LRESULT CMainDlg::OnViewLog(WORD, WORD, HWND, BOOL&) {
    CString logPath = GetLogPath();
    
    // Create and show log viewer dialog
    CLogViewerDlg dlg;
    dlg.m_strLogPath = logPath;
    dlg.DoModal(m_hWnd);
    return 0;
}

LRESULT CMainDlg::OnNewSession(WORD, WORD, HWND, BOOL&) {
    // Prompt for new session
    CSessionDlg sessionDlg;
    if (sessionDlg.DoModal(m_hWnd) == IDOK) {
        m_strJobName = sessionDlg.m_strJobName;
        m_strProdLine = sessionDlg.m_strProdLine;
        
        // Update job label
        CString jobLabel;
        jobLabel.Format(_T("Job: %s [%s]"), m_strJobName, m_strProdLine);
        SetDlgItemText(IDC_JOB_LABEL, jobLabel);
        
        // Reset scan state
        SetDlgItemText(IDC_SCAN1, _T(""));
        SetDlgItemText(IDC_SCAN2, _T(""));
        SetDlgItemText(IDC_RESULT, _T("Waiting for scan..."));
        isMatch = -1;
        currentScan = 0;
        Invalidate();
    }
    return 0;
}

// --------------------------------------------------------------------------
// SMART PARSING
// --------------------------------------------------------------------------
ParsedData CMainDlg::ParseBarcodeSmart(CString raw)
{
	ParsedData data;
	data.Raw = raw;
	raw.Trim();

	// ANSI FORMAT - extract part after 'A' marker
	int rsPos = raw.Find((WCHAR)0x1E); 
	if (rsPos != -1) {
		int partPrefix = raw.Find(_T("A"), rsPos); 
		if (partPrefix != -1) {
			int endPos = -1;
			CString searchArea = raw.Mid(partPrefix + 1);
			int posRS = searchArea.Find((WCHAR)0x1E);
			int posUS = searchArea.Find((WCHAR)0x1F);
			int posGS = searchArea.Find((WCHAR)0x1D);
			
			if (posRS != -1) endPos = posRS;
			if (posUS != -1 && (endPos == -1 || posUS < endPos)) endPos = posUS;
			if (posGS != -1 && (endPos == -1 || posGS < endPos)) endPos = posGS;
			
			data.CleanPart = (endPos == -1) ? searchArea : searchArea.Left(endPos);
			data.Type = _T("ANSI");
			raw = data.CleanPart; 
		}
	}

	// KPM CUSTOMER FORMAT
	if (raw.Left(4) == _T("KPM-")) { 
		data.Type = _T("KPM"); 
		// Extract index if present
		int dashPos = raw.Find(_T('-'), 4);
		if (dashPos != -1) {
			data.CleanPart = raw.Left(dashPos);
			data.Index = raw.Mid(dashPos + 1);
		} else {
			data.CleanPart = raw;
		}
		return data; 
	}
	
	// KR CUSTOMER FORMAT
	if (raw.Left(3) == _T("KR-")) { 
		data.Type = _T("KR");
		// Extract index if present
		int dashPos = raw.Find(_T('-'), 3);
		if (dashPos != -1) {
			data.CleanPart = raw.Left(dashPos);
			data.Index = raw.Mid(dashPos + 1);
		} else {
			data.CleanPart = raw;
		}
		return data; 
	}
	
	// BETA CALCO FORMATS
	if (raw.Left(5) == _T("LEDM-") || raw.Left(4) == _T("LEDM")) {
		data.Type = _T("BETA");
		data.CleanPart = raw;
		return data;
	}
	if (raw.Left(5) == _T("TBLC-") || raw.Left(4) == _T("TBLC")) {
		data.Type = _T("BETA");
		data.CleanPart = raw;
		return data;
	}

	// CCI M1 FORMAT (1XXXX-XX or 2XXXX-XX)
	int firstDash = raw.Find(_T('-'));
	if (firstDash != -1) {
		if (firstDash == 7 && raw.GetLength() >= 8) {
			WCHAR firstChar = raw.GetAt(0);
			if (firstChar == '1' || firstChar == '2') {
				data.Type = _T("CCI");
				data.CleanPart = raw.Left(7); 
				data.BaseID = raw.Mid(1, 4); 
				data.Version = raw.Mid(5, 2);
				if (raw.GetLength() > 8) {
					data.Index = raw.Mid(8);
				}
				return data;
			}
		}
		// CCI LEGACY FORMAT (XXXXX-XX-XXXX)
		if (firstDash == 5) {
			int secondDash = raw.Find(_T('-'), firstDash + 1);
			if (secondDash != -1) {
				data.Type = _T("CCI");
				data.CleanPart = raw.Left(secondDash); 
				data.BaseID = raw.Left(5);             
				data.Version = raw.Mid(6, 2);
				if (raw.GetLength() > secondDash + 1) {
					data.Index = raw.Mid(secondDash + 1);
				}
				return data;
			}
		}
	} else if (raw.GetLength() == 7 && (raw.GetAt(0) == '1' || raw.GetAt(0) == '2')) {
		// M1 without index
		data.Type = _T("CCI");
		data.CleanPart = raw;
		data.BaseID = raw.Mid(1, 4);
		data.Version = raw.Mid(5, 2);
		return data;
	}

	// UNDEFINED - Just compare as-is
	data.CleanPart = raw;
	data.Type = _T("UND");
	return data;
}

// Format display string with type and index info
CString CMainDlg::FormatDisplayString(ParsedData &data)
{
	CString display;
	
	if (data.Type == _T("UND")) {
		// Unknown type - just show the part
		display = data.CleanPart;
	} else if (data.Index.IsEmpty()) {
		// No index - show type and part
		display.Format(_T("[%s] %s"), data.Type, data.CleanPart);
	} else {
		// Has index - show type, part, and index
		display.Format(_T("[%s|%s] %s"), data.Type, data.Index, data.CleanPart);
	}
	
	return display;
}

// --------------------------------------------------------------------------
// LOGGING
// --------------------------------------------------------------------------
CString CMainDlg::GetLogPath()
{
	// Try different possible storage locations in order of preference
	CString possiblePaths[] = {
		_T("\\FlashDisk\\ScanLog.csv"),
		_T("\\Storage Card\\ScanLog.csv"),
		_T("\\Temp\\ScanLog.csv"),
		_T("\\Windows\\Temp\\ScanLog.csv"),
		_T("\\ScanLog.csv")  // Root as last resort
	};
	
	for (int i = 0; i < 5; i++) {
		CString testPath = possiblePaths[i];
		CString dirPath = testPath.Left(testPath.ReverseFind('\\'));
		
		// Check if directory exists
		DWORD attribs = GetFileAttributes(dirPath);
		if (attribs != INVALID_FILE_ATTRIBUTES && (attribs & FILE_ATTRIBUTE_DIRECTORY)) {
			// Directory exists - try to create/open a test file
			HANDLE hTest = CreateFile(testPath, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if (hTest != INVALID_HANDLE_VALUE) {
				CloseHandle(hTest);
				return testPath;  // This path works!
			}
		}
	}
	
	// If we get here, no path worked - return first one and let error handling deal with it
	return possiblePaths[0];
}

BOOL CMainDlg::IsDiskSpaceLow()
{
	CString logPath = GetLogPath();
	CString dirPath = logPath.Left(logPath.ReverseFind('\\'));
	if (dirPath.IsEmpty()) dirPath = _T("\\");
	
	ULARGE_INTEGER freeBytes, totalBytes, totalFree;
	if (GetDiskFreeSpaceEx(dirPath, &freeBytes, &totalBytes, &totalFree))
		if (freeBytes.QuadPart < MIN_DISK_SPACE) return TRUE;
	return FALSE;
}

BOOL CMainDlg::FlushLogToNetwork()
{
	CString sourcePath = GetLogPath();
	
	// Check if local log file exists
	WIN32_FIND_DATA findData;
	HANDLE hFind = FindFirstFile(sourcePath, &findData);
	if (hFind == INVALID_HANDLE_VALUE) {
		MessageBox(_T("No local log file found to flush."), _T("Info"), MB_OK | MB_ICONINFORMATION);
		return TRUE; // Not an error - just no file
	}
	FindClose(hFind);
	
	// Check file size
	DWORD fileSize = findData.nFileSizeLow;
	if (fileSize == 0) {
		MessageBox(_T("Local log file is empty."), _T("Info"), MB_OK | MB_ICONINFORMATION);
		return TRUE;
	}

	// Generate timestamped destination filename
	SYSTEMTIME st;
	GetLocalTime(&st);
	CString destPath;
	destPath.Format(_T("\\\\CCI02\\CCI Data\\Public\\SMT Department\\Scan_Logs\\Log_%04d-%02d-%02d_%02d-%02d-%02d.csv"), 
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

	// Verify network path exists
	CString networkDir = _T("\\\\CCI02\\CCI Data\\Public\\SMT Department\\Scan_Logs");
	DWORD attribs = GetFileAttributes(networkDir);
	if (attribs == INVALID_FILE_ATTRIBUTES) {
		CString msg;
		msg.Format(_T("Network path not accessible:\n%s\n\nCheck network connection."), networkDir);
		MessageBox(msg, _T("Network Error"), MB_OK | MB_ICONERROR);
		return FALSE;
	}

	// Copy file to network
	if (!CopyFile(sourcePath, destPath, FALSE)) {
		DWORD err = GetLastError();
		CString msg;
		msg.Format(_T("Failed to copy log to network.\nError code: %d\n\nFile: %s"), err, destPath);
		MessageBox(msg, _T("Copy Error"), MB_OK | MB_ICONERROR);
		return FALSE;
	}
	
	// Verify the copy succeeded by checking destination file
	HANDLE hVerify = FindFirstFile(destPath, &findData);
	if (hVerify == INVALID_HANDLE_VALUE) {
		MessageBox(_T("Copy reported success but destination file not found!"), _T("Warning"), MB_OK | MB_ICONWARNING);
		return FALSE;
	}
	FindClose(hVerify);
	
	// Delete local file only after successful copy verification
	if (!DeleteFile(sourcePath)) {
		MessageBox(_T("Warning: Network copy succeeded but couldn't delete local file."), _T("Warning"), MB_OK | MB_ICONWARNING);
		return TRUE; // Copy succeeded, so return TRUE
	}
	
	// Success message with details
	CString successMsg;
	successMsg.Format(_T("Log flushed successfully!\n\nFile: Log_%04d-%02d-%02d_%02d-%02d-%02d.csv\nSize: %d bytes"), 
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, fileSize);
	MessageBox(successMsg, _T("Success"), MB_OK | MB_ICONINFORMATION);
	
	return TRUE;
}

void CMainDlg::WriteLogToCSV(ParsedData s1, ParsedData s2, CString status)
{
	if (!m_bLoggingEnabled) return;

	if (IsDiskSpaceLow()) {
		int result = MessageBox(_T("WARNING: Device memory low!\nFlush logs to network?"), _T("Safety Alert"), MB_YESNO | MB_ICONEXCLAMATION | MB_TOPMOST);
		if (result == IDYES) {
			if (!FlushLogToNetwork()) {
				m_bLoggingEnabled = FALSE;
				return;
			}
		} else {
			m_bLoggingEnabled = FALSE;
			return;
		}
	}

	CString logPath = GetLogPath();
	
	// Check if file exists to determine if we need to write header
	BOOL bFileExists = (GetFileAttributes(logPath) != INVALID_FILE_ATTRIBUTES);

	// Open file for writing (append mode)
	HANDLE hFile = CreateFile(logPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		DWORD err = GetLastError();
		CString msg;
		msg.Format(_T("ERROR: Could not open log file!\n\nPath: %s\nError: %d\n\nLogging disabled."), logPath, err);
		MessageBox(msg, _T("Logging Error"), MB_OK | MB_ICONERROR);
		m_bLoggingEnabled = FALSE;
		return;
	}
	
	// Seek to end of file for appending
	SetFilePointer(hFile, 0, NULL, FILE_END);
	
	// Write CSV header if new file
	if (!bFileExists || GetFileSize(hFile, NULL) == 0) {
		CString header = _T("Timestamp,JobName,ProdLine,Status,Warning,Type1,Part1,Index1,Raw1,Type2,Part2,Index2,Raw2\r\n");
		CT2A asciiHeader(header);
		DWORD bytesWritten;
		WriteFile(hFile, asciiHeader.m_psz, strlen(asciiHeader.m_psz), &bytesWritten, NULL);
	}
	
	SYSTEMTIME st;
	GetLocalTime(&st);
	
	// Check if same source was scanned twice (index match warning)
	CString warning = _T("");
	if (!s1.Index.IsEmpty() && !s2.Index.IsEmpty() && s1.Index == s2.Index) {
		warning = _T("SAME_SOURCE");
	}
	// Check if either part has no index (manual entry of damaged code)
	else if (s1.Index.IsEmpty() || s2.Index.IsEmpty()) {
		warning = _T("MANUAL_ENTRY");
	}
	
	// Sanitize raw data - remove any CR/LF characters that would break CSV format
	CString raw1Clean = s1.Raw;
	raw1Clean.Remove('\r');
	raw1Clean.Remove('\n');
	CString raw2Clean = s2.Raw;
	raw2Clean.Remove('\r');
	raw2Clean.Remove('\n');
	
	// CSV Format: Timestamp,JobName,ProdLine,Status,Warning,Type1,Part1,Index1,Raw1,Type2,Part2,Index2,Raw2
	CString line;
	line.Format(_T("%04d-%02d-%02d %02d:%02d:%02d,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\r\n"),
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
		m_strJobName, m_strProdLine,
		status, warning,
		s1.Type, s1.CleanPart, s1.Index, raw1Clean,
		s2.Type, s2.CleanPart, s2.Index, raw2Clean);
		
	CT2A ascii(line); 
	DWORD bytesWritten;
	if (!WriteFile(hFile, ascii.m_psz, strlen(ascii.m_psz), &bytesWritten, NULL)) {
		CloseHandle(hFile);
		MessageBox(_T("ERROR: Failed to write to log file!"), _T("Logging Error"), MB_OK | MB_ICONERROR);
		m_bLoggingEnabled = FALSE;
		return;
	}
	
	CloseHandle(hFile);
}

// --------------------------------------------------------------------------
// PROCESSING & SCANNER EVENTS
// --------------------------------------------------------------------------
void CMainDlg::ProcessScanData(CString rawString)
{
    ParsedData currentData;
    if (m_bAutoParse) {
		currentData = ParseBarcodeSmart(rawString);
	} else { 
		currentData.Raw = rawString; 
		currentData.CleanPart = rawString; 
		currentData.Type = _T("RAW"); 
	}

    if (currentScan == 0) {
        // FIRST SCAN - store data and wait for second
        scan1Data = currentData;
        SetDlgItemText(IDC_SCAN1, FormatDisplayString(currentData));
        SetDlgItemText(IDC_SCAN2, _T(""));
        SetDlgItemText(IDC_RESULT, _T("Scan part #2..."));
        isMatch = -1;  // YELLOW - waiting for second scan
        currentScan = 1;
        
        // Force repaint of all boxes
        ::InvalidateRect(GetDlgItem(IDC_SCAN1), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_SCAN2), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_RESULT), NULL, TRUE);
        ::UpdateWindow(m_hWnd);
        
    } else {
        // SECOND SCAN - Compare and show result
        scan2Data = currentData;
        SetDlgItemText(IDC_SCAN2, FormatDisplayString(currentData));

        int resourceId;
        CString logStatus;
        
        if (scan1Data.CleanPart.Compare(currentData.CleanPart) == 0) {
            // MATCH
            SetDlgItemText(IDC_RESULT, _T("MATCH - GOOD"));
            isMatch = 1;  // GREEN
            resourceId = IDR_WAVE9 + (rand() % 8);
            logStatus = _T("MATCH");
        } else {
            // MISMATCH
            SetDlgItemText(IDC_RESULT, _T("MISMATCH - BAD"));
            isMatch = 0;  // RED
            resourceId = IDR_WAVE1 + (rand() % 8);
            logStatus = _T("MISMATCH");
        }
        
        // Force repaint of all boxes
        ::InvalidateRect(GetDlgItem(IDC_SCAN1), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_SCAN2), NULL, TRUE);
        ::InvalidateRect(GetDlgItem(IDC_RESULT), NULL, TRUE);
        ::UpdateWindow(m_hWnd);
        
        if (m_bAudioEnabled) PlayWaveResource(resourceId);
        if (m_bLoggingEnabled) WriteLogToCSV(scan1Data, scan2Data, logStatus);
        
        // Reset for next scan cycle - important!
        currentScan = 0;
    }
}

void CMainDlg::OnDcdScan() {
    DWORD stringLen = 0;
    CODE_ID codeID;
    DecodeReadString(hDcd, reqID, &stringLen, NULL, 0, &codeID);
    std::vector<WCHAR> buffer(stringLen + 1);
    DecodeReadString(hDcd, reqID, &stringLen, &buffer[0], stringLen, &codeID);
    
    CString scannedData(&buffer[0]);
    
    // If manual dialog is open, send scan there
    if (m_hWndManualDlg && ::IsWindow(m_hWndManualDlg)) {
        ::SetDlgItemText(m_hWndManualDlg, IDC_EDIT_MANUAL, scannedData);
    } else {
        // Normal processing
        ProcessScanData(scannedData);
    }
}

void CMainDlg::OnDcdTimeout() {
	SetDlgItemText(IDC_SCAN1, _T("TIMEOUT"));
}

// --------------------------------------------------------------------------
// AUDIO HELPER
// --------------------------------------------------------------------------
void CMainDlg::PlayWaveResource(UINT resourceId) {
	if (!m_bAudioEnabled) return;
	HMODULE hModule = GetModuleHandle(NULL);
	HRSRC hResInfo = FindResource(hModule, MAKEINTRESOURCE(resourceId), _T("WAVE"));
	if (!hResInfo) return;
	HGLOBAL hResData = LoadResource(hModule, hResInfo);
	if (!hResData) return;
	DWORD dataSize = SizeofResource(hModule, hResInfo);
	LPVOID pResData = LockResource(hResData);
	WAVData* wavData = reinterpret_cast<WAVData*>(pResData);
	if (strncmp(wavData->riff.chunkID, "RIFF", 4) != 0) return;

	HWAVEOUT hWaveOut;
	if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wavData->wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;

	short* audioData = reinterpret_cast<short*>(reinterpret_cast<LPSTR>(wavData) + sizeof(WAVData));
	int numSamples = (dataSize - sizeof(WAVData)) / sizeof(short);
	for (int i = 0; i < numSamples; i++) {
		int amplified = audioData[i] * 2; 
		if (amplified > 32767) amplified = 32767;
		if (amplified < -32768) amplified = -32768;
		audioData[i] = static_cast<short>(amplified);
	}
	WAVEHDR waveHdr = {0};
	waveHdr.lpData = reinterpret_cast<LPSTR>(audioData);
	waveHdr.dwBufferLength = dataSize - sizeof(WAVData);
	waveOutPrepareHeader(hWaveOut, &waveHdr, sizeof(WAVEHDR));
	waveOutWrite(hWaveOut, &waveHdr, sizeof(WAVEHDR));
	while (!(waveHdr.dwFlags & WHDR_DONE)) Sleep(50);
	waveOutUnprepareHeader(hWaveOut, &waveHdr, sizeof(WAVEHDR));
	waveOutClose(hWaveOut);
}

void CMainDlg::DecodeEventListenerThread(CMainDlg *dlgPtr)
{
	DWORD result;
	while (1) {
		result = WaitForMultipleObjects(DECODE_EVENT_COUNT, dlgPtr->hEvents, FALSE, INFINITE);
		switch (result) {
			case DCD_READ_EVENT_WAIT_OBJECT: dlgPtr->OnDcdScan(); break;
			case DCD_TIMEOUT_EVENT_WAIT_OBJECT: dlgPtr->OnDcdTimeout(); break;
			default: return;
		}
	}
}

// --------------------------------------------------------------------------
// LOG VIEWER DIALOG IMPLEMENTATION
// --------------------------------------------------------------------------
LRESULT CLogViewerDlg::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
{
    // Initialize common controls (required for list view)
    InitCommonControls();
    
    // Make dialog fullscreen
    RECT rcWorkArea;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &rcWorkArea, 0);
    MoveWindow(rcWorkArea.left, rcWorkArea.top, 
        rcWorkArea.right - rcWorkArea.left, 
        rcWorkArea.bottom - rcWorkArea.top, TRUE);
    
    // Get actual client area after resize
    RECT rcClient;
    GetClientRect(&rcClient);
    
    // Create list view control programmatically
    HWND hwndList = CreateWindowEx(
        0,
        _T("SysListView32"),
        _T(""),
        WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL,
        2, 2,
        rcClient.right - 4, rcClient.bottom - 24,
        m_hWnd,
        (HMENU)IDC_LOG_LIST,
        GetModuleHandle(NULL),
        NULL);
    
    if (!hwndList) {
        MessageBox(_T("ERROR: Could not create list control!"), _T("Error"), MB_OK);
        EndDialog(IDCANCEL);
        return TRUE;
    }
    
    // Move close button to bottom center
    HWND hwndClose = GetDlgItem(IDOK);
    if (hwndClose) {
        int btnWidth = 60;
        int btnHeight = 20;
        ::MoveWindow(hwndClose, 
            (rcClient.right - btnWidth) / 2, rcClient.bottom - btnHeight - 2,
            btnWidth, btnHeight, TRUE);
    }
    
    // Load and display log data
    if (LoadLogFile()) {
        PopulateListView();
    } else {
        // Single message for any error (file missing, empty, or unreadable)
        MessageBox(_T("No log data available yet."), _T("Info"), MB_OK);
    }
    
    return TRUE;
}

LRESULT CLogViewerDlg::OnClose(WORD, WORD, HWND, BOOL&)
{
    EndDialog(IDOK);
    return 0;
}

BOOL CLogViewerDlg::LoadLogFile()
{
    m_logEntries.clear();
    
    // Check if log exists
    WIN32_FIND_DATA findData;
    HANDLE hFind = FindFirstFile(m_strLogPath, &findData);
    if (hFind == INVALID_HANDLE_VALUE) {
        return FALSE;  // Let OnInitDialog handle the message
    }
    FindClose(hFind);
    
    // Read the log file
    HANDLE hFile = CreateFile(m_strLogPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        return FALSE;  // Let OnInitDialog handle the message
    }
    
    DWORD fileSize = GetFileSize(hFile, NULL);
    if (fileSize == 0 || fileSize == INVALID_FILE_SIZE) {
        CloseHandle(hFile);
        return FALSE;  // Let OnInitDialog handle the message
    }
    
    // Read entire file
    std::vector<char> buffer(fileSize + 1);
    DWORD bytesRead;
    if (!ReadFile(hFile, &buffer[0], fileSize, &bytesRead, NULL)) {
        CloseHandle(hFile);
        return FALSE;  // Let OnInitDialog handle the message
    }
    buffer[bytesRead] = '\0';
    CloseHandle(hFile);
    
    // Convert to Unicode
    CA2T logText(&buffer[0]);
    CString allText(logText.m_psz);
    
    // Parse CSV line by line - handle both \r\n and \n
    allText.Replace(_T("\r\n"), _T("\n"));  // Normalize line endings
    
    int pos = 0;
    CString line;
    BOOL isHeader = TRUE;
    int lineCount = 0;
    
    while (pos < allText.GetLength()) {
        int nextPos = allText.Find('\n', pos);
        if (nextPos == -1) {
            line = allText.Mid(pos);
            pos = allText.GetLength();
        } else {
            line = allText.Mid(pos, nextPos - pos);
            pos = nextPos + 1;
        }
        
        line.Trim();
        if (line.IsEmpty()) continue;
        
        lineCount++;
        
        // Skip header line
        if (isHeader) {
            isHeader = FALSE;
            continue;
        }
        
        // Parse CSV: Timestamp,Status,Warning,Type1,Part1,Index1,Raw1,Type2,Part2,Index2,Raw2
        LogEntry entry;
        int fieldNum = 0;
        int fieldPos = 0;
        CString field;
        
        while (fieldNum < 11) {
            int commaPos = line.Find(',', fieldPos);
            if (commaPos == -1) {
                field = line.Mid(fieldPos);
                fieldPos = line.GetLength();
            } else {
                field = line.Mid(fieldPos, commaPos - fieldPos);
                fieldPos = commaPos + 1;
            }
            
            // Extract only fields we care about
            if (fieldNum == 0) entry.timestamp = field;      // Timestamp
            else if (fieldNum == 1) entry.status = field;    // Status
            else if (fieldNum == 2) entry.warning = field;   // Warning
            else if (fieldNum == 4) entry.part1 = field;     // Part1
            else if (fieldNum == 8) entry.part2 = field;     // Part2
            
            fieldNum++;
            if (fieldPos >= line.GetLength()) break;
        }
        
        // Only add if we got valid data
        if (!entry.timestamp.IsEmpty() && !entry.status.IsEmpty()) {
            // Create combined part display
            if (entry.status == _T("MATCH")) {
                // Show only part1 for matches
                entry.displayPart = entry.part1;
            } else {
                // Show "part1 <> part2" for mismatches
                entry.displayPart.Format(_T("%s <> %s"), entry.part1, entry.part2);
            }
            
            m_logEntries.push_back(entry);
        }
    }
    
    return (m_logEntries.size() > 0);
}

void CLogViewerDlg::PopulateListView()
{
    HWND hwndList = GetDlgItem(IDC_LOG_LIST);
    
    // Set extended styles for better appearance
    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    
    // Set up columns - only 2 columns now
    LVCOLUMN lvc;
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;
    
    lvc.pszText = _T("Date/Time");
    lvc.cx = 85;  // Wider for full date/time
    ListView_InsertColumn(hwndList, 0, &lvc);
    
    lvc.pszText = _T("Part Number");
    lvc.cx = 145;  // Adjusted
    ListView_InsertColumn(hwndList, 1, &lvc);
    
    // Add items (most recent first)
    LVITEM lvi;
    lvi.mask = LVIF_TEXT | LVIF_PARAM;
    
    for (int i = (int)m_logEntries.size() - 1; i >= 0; i--) {
        LogEntry& entry = m_logEntries[i];
        
        // Use full timestamp (date and time)
        CString fullDateTime = entry.timestamp;
        
        int itemIndex = ListView_GetItemCount(hwndList);
        
        // Encode status+warning in lParam for custom draw:
        // 0 = MISMATCH (red)
        // 1 = MATCH (green)
        // 2 = MATCH + SAME_SOURCE (yellow)
        // 3 = MANUAL_ENTRY (orange) - damaged barcode typed in
        LPARAM colorCode = 0;
        if (entry.warning == _T("MANUAL_ENTRY")) {
            colorCode = 3;  // Orange - manual/damaged code
        } else if (entry.status == _T("MATCH")) {
            if (entry.warning == _T("SAME_SOURCE")) {
                colorCode = 2;  // Yellow - same source scanned twice
            } else {
                colorCode = 1;  // Green - normal match
            }
        } else {
            colorCode = 0;  // Red - mismatch
        }
        
        lvi.iItem = itemIndex;
        lvi.iSubItem = 0;
        lvi.pszText = (LPTSTR)(LPCTSTR)fullDateTime;
        lvi.lParam = colorCode;
        ListView_InsertItem(hwndList, &lvi);
        
        // Part number (combined display) - use SetItemText for subitem
        CString partDisplay = entry.displayPart;
        if (partDisplay.IsEmpty()) {
            partDisplay = _T("(no part)");  // Fallback
        }
        
        ListView_SetItemText(hwndList, itemIndex, 1, (LPTSTR)(LPCTSTR)partDisplay);
    }
}

// Handle custom draw for row coloring
LRESULT CLogViewerDlg::OnNotify(UINT, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    LPNMHDR pnmh = (LPNMHDR)lParam;
    
    if (pnmh->idFrom == IDC_LOG_LIST && pnmh->code == NM_CUSTOMDRAW) {
        LPNMLVCUSTOMDRAW lplvcd = (LPNMLVCUSTOMDRAW)lParam;
        
        switch (lplvcd->nmcd.dwDrawStage) {
            case CDDS_PREPAINT:
                return CDRF_NOTIFYITEMDRAW;
                
            case CDDS_ITEMPREPAINT:
                // Color rows based on status+warning (stored in lParam)
                // 0 = MISMATCH - Light Red
                // 1 = MATCH - Light Green
                // 2 = MATCH + SAME_SOURCE - Yellow
                // 3 = MISMATCH + manual - Orange
                switch (lplvcd->nmcd.lItemlParam) {
                    case 0:
                        // MISMATCH - Dark red (RGB 220, 20, 60) - Crimson
                        lplvcd->clrTextBk = RGB(220, 20, 60);
                        lplvcd->clrText = RGB(255, 255, 255);  // White text for readability
                        break;
                    case 1:
                        // MATCH - Light green (RGB 144, 238, 144)
                        lplvcd->clrTextBk = RGB(144, 238, 144);
                        lplvcd->clrText = RGB(0, 0, 0);  // Black text
                        break;
                    case 2:
                        // MATCH + SAME_SOURCE - Light yellow (RGB 255, 255, 153)
                        lplvcd->clrTextBk = RGB(255, 255, 153);
                        lplvcd->clrText = RGB(0, 0, 0);  // Black text
                        break;
                    case 3:
                        // MANUAL_ENTRY - Light orange (RGB 255, 200, 124)
                        lplvcd->clrTextBk = RGB(255, 200, 124);
                        lplvcd->clrText = RGB(0, 0, 0);  // Black text
                        break;
                    default:
                        lplvcd->clrTextBk = RGB(255, 255, 255);  // White fallback
                        lplvcd->clrText = RGB(0, 0, 0);  // Black text
                        break;
                }
                return CDRF_NEWFONT;
        }
    }
    
    bHandled = FALSE;
    return 0;
}

// --------------------------------------------------------------------------
// SESSION DIALOG IMPLEMENTATION
// --------------------------------------------------------------------------
LRESULT CSessionDlg::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
{
    CenterWindow(GetParent());
    
    // Populate production line combo box
    HWND hwndCombo = GetDlgItem(IDC_COMBO_LINE);
    ::SendMessage(hwndCombo, CB_ADDSTRING, 0, (LPARAM)_T("Line1"));
    ::SendMessage(hwndCombo, CB_ADDSTRING, 0, (LPARAM)_T("Line2"));
    ::SendMessage(hwndCombo, CB_SETCURSEL, 0, 0);  // Select Line1 by default
    
    return TRUE;  // Let system set focus
}

LRESULT CSessionDlg::OnOK(WORD, WORD, HWND, BOOL&)
{
    // Get job name
    GetDlgItemText(IDC_EDIT_JOBNAME, m_strJobName.GetBuffer(200), 200);
    m_strJobName.ReleaseBuffer();
    m_strJobName.Trim();
    
    if (m_strJobName.IsEmpty()) {
        MessageBox(_T("Please enter a job name"), _T("Required"), MB_OK);
        return 0;
    }
    
    // Get production line
    HWND hwndCombo = GetDlgItem(IDC_COMBO_LINE);
    int sel = ::SendMessage(hwndCombo, CB_GETCURSEL, 0, 0);
    if (sel == 0) {
        m_strProdLine = _T("Line1");
    } else {
        m_strProdLine = _T("Line2");
    }
    
    EndDialog(IDOK);
    return 0;
}

LRESULT CSessionDlg::OnCancel(WORD, WORD, HWND, BOOL&)
{
    EndDialog(IDCANCEL);
    return 0;
}

LRESULT CSessionDlg::OnAuto(WORD, WORD, HWND, BOOL&)
{
    CString detectedJob = AutoDetectJob();
    
    if (!detectedJob.IsEmpty()) {
        SetDlgItemText(IDC_EDIT_JOBNAME, detectedJob);
        MessageBox(_T("Job auto-detected!"), _T("Success"), MB_OK | MB_ICONINFORMATION);
    } else {
        MessageBox(_T("Could not auto-detect job.\n\nNetwork paths may be inaccessible.\nPlease enter job name manually."), 
            _T("Auto-Detect Failed"), MB_OK | MB_ICONWARNING);
    }
    
    return 0;
}

CString CSessionDlg::AutoDetectJob()
{
    // Get selected production line
    HWND hwndCombo = GetDlgItem(IDC_COMBO_LINE);
    int sel = ::SendMessage(hwndCombo, CB_GETCURSEL, 0, 0);
    
    // Define network paths based on production line
    CString paths[3];
    CString extensions[3];
    
    if (sel == 0) {  // Line1
        paths[0] = _T("\\\\F38-C1003\\Prg\\");
        paths[1] = _T("\\\\1700L1085\\Prg\\");
        paths[2] = _T("\\\\RS17C1035\\Prg\\");
        extensions[0] = _T("*.x01");
        extensions[1] = _T("*.e47");
        extensions[2] = _T("*.x01s");
    } else {  // Line2
        paths[0] = _T("\\\\F22-C1173\\prg\\");
        paths[1] = _T("\\\\1800L1033\\Prg\\");
        paths[2] = _T("");  // Line2 only has 2 paths
        extensions[0] = _T("*.x52");
        extensions[1] = _T("*.e48");
        extensions[2] = _T("");
    }
    
    // Track most recent file across all paths
    FILETIME mostRecentTime = {0, 0};
    CString mostRecentFile;
    
    // Search each path
    for (int i = 0; i < 3; i++) {
        if (paths[i].IsEmpty()) continue;
        
        CString searchPattern = paths[i] + extensions[i];
        WIN32_FIND_DATA findData;
        HANDLE hFind = FindFirstFile(searchPattern, &findData);
        
        if (hFind == INVALID_HANDLE_VALUE) {
            // Path not accessible, continue to next
            continue;
        }
        
        do {
            // Skip directories
            if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                continue;
            }
            
            // Compare file times
            if (CompareFileTime(&findData.ftLastWriteTime, &mostRecentTime) > 0) {
                mostRecentTime = findData.ftLastWriteTime;
                
                // Extract filename without extension
                CString filename = findData.cFileName;
                int dotPos = filename.ReverseFind('.');
                if (dotPos != -1) {
                    mostRecentFile = filename.Left(dotPos);
                } else {
                    mostRecentFile = filename;
                }
            }
            
        } while (FindNextFile(hFind, &findData));
        
        FindClose(hFind);
    }
    
    return mostRecentFile;
}

// --------------------------------------------------------------------------
// MANUAL ENTRY DIALOG IMPLEMENTATION
// --------------------------------------------------------------------------
LRESULT CManualEntryDlg::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
{
    CenterWindow(GetParent());
    
    // Register this dialog with main dialog
    if (m_pMainDlg) {
        m_pMainDlg->m_hWndManualDlg = m_hWnd;
    }
    
    // Set focus to edit control
    ::SetFocus(GetDlgItem(IDC_EDIT_MANUAL));
    
    return FALSE; // We set focus manually
}

LRESULT CManualEntryDlg::OnDestroy(UINT, WPARAM, LPARAM, BOOL&)
{
    // Unregister from main dialog
    if (m_pMainDlg) {
        m_pMainDlg->m_hWndManualDlg = NULL;
    }
    return 0;
}

LRESULT CManualEntryDlg::OnOK(WORD, WORD, HWND, BOOL&)
{
    GetDlgItemText(IDC_EDIT_MANUAL, m_strResult.GetBuffer(200), 200);
    m_strResult.ReleaseBuffer();
    m_strResult.Trim();
    
    if (m_strResult.IsEmpty()) {
        MessageBox(_T("Please enter a part number"), _T("Input Required"), MB_OK);
        return 0;
    }
    
    EndDialog(IDOK);
    return 0;
}

LRESULT CManualEntryDlg::OnCancel(WORD, WORD, HWND, BOOL&)
{
    EndDialog(IDCANCEL);
    return 0;
}