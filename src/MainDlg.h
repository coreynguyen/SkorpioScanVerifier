// MainDlg.h : Declaration of the CMainDlg

#ifndef __MAINDLG_H_
#define __MAINDLG_H_

#include "../res/resourceppc.h"		// main symbols
#include <atlbase.h>
#include <atlwin.h>
#include <atlstr.h>
#include <vector>
#include <mmsystem.h> // Audio

// --- WAV STRUCTS ---
#pragma pack(push, 1)
struct RIFFHeader { char chunkID[4]; unsigned int chunkSize; char format[4]; };
struct WAVEChunk { char id[4]; unsigned int size; };
struct WAVData { RIFFHeader riff; WAVEChunk formatChunk; WAVEFORMATEX wf; };
#pragma pack(pop)

// --- SDK DEFINITIONS ---
#define READ_EVENT_INDEX		0
#define TIMEOUT_EVENT_INDEX		1
#define DECODE_EVENT_COUNT		2
#define DCD_READ_EVENT_WAIT_OBJECT		(WAIT_OBJECT_0+READ_EVENT_INDEX)
#define DCD_TIMEOUT_EVENT_WAIT_OBJECT	(WAIT_OBJECT_0+TIMEOUT_EVENT_INDEX)
#define MAX_DEVICES				9
#define DEVICE_NAME_LENGTH		6

// --- PARSING STRUCTURE ---
struct ParsedData {
	CString Raw;        // Original scanned data
	CString CleanPart;  // Part number for comparison
	CString Type;       // "CCI", "KPM", "KR", "BETA", "UND", "ANSI"
	CString BaseID;     // Base part ID (CCI only)
	CString Version;    // Version code (CCI only)
	CString Index;      // Reel/batch index (if available)

	ParsedData() { Type = _T("UND"); }
};

// Forward declaration
class CMainDlg;

// --------------------------------------------------------------------------
// LOG VIEWER DIALOG CLASS
// --------------------------------------------------------------------------
struct LogEntry {
    CString timestamp;
    CString status;
    CString warning;  // SAME_SOURCE or empty
    CString part1;
    CString part2;
    CString displayPart;  // Combined part display
};

class CLogViewerDlg : public CDialogImpl<CLogViewerDlg>
{
public:
    enum { IDD = IDD_LOGVIEWER };
    
    CString m_strLogPath;
    std::vector<LogEntry> m_logEntries;
    
    CLogViewerDlg() {}
    
    BEGIN_MSG_MAP(CLogViewerDlg)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_NOTIFY, OnNotify)
        COMMAND_ID_HANDLER(IDOK, OnClose)
        COMMAND_ID_HANDLER(IDCANCEL, OnClose)
    END_MSG_MAP()
    
    LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnNotify(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnClose(WORD, WORD, HWND, BOOL&);
    
    BOOL LoadLogFile();
    void PopulateListView();
};

// --------------------------------------------------------------------------
// SESSION DIALOG CLASS
// --------------------------------------------------------------------------
class CSessionDlg : public CDialogImpl<CSessionDlg>
{
public:
    enum { IDD = IDD_SESSIONDLG };
    
    CString m_strJobName;
    CString m_strProdLine;
    
    CSessionDlg() {}
    
    BEGIN_MSG_MAP(CSessionDlg)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        COMMAND_ID_HANDLER(IDOK, OnOK)
        COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
        COMMAND_ID_HANDLER(IDC_BTN_AUTO, OnAuto)
    END_MSG_MAP()
    
    LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnOK(WORD, WORD, HWND, BOOL&);
    LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
    LRESULT OnAuto(WORD, WORD, HWND, BOOL&);
    
    CString AutoDetectJob();
};

// --------------------------------------------------------------------------
// MANUAL ENTRY DIALOG CLASS
// --------------------------------------------------------------------------
class CManualEntryDlg : public CDialogImpl<CManualEntryDlg>
{
public:
    enum { IDD = IDD_MANUALDLG };
    
    CString m_strResult;
    CMainDlg* m_pMainDlg;
    
    CManualEntryDlg() : m_pMainDlg(NULL) {}
    
    BEGIN_MSG_MAP(CManualEntryDlg)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
        COMMAND_ID_HANDLER(IDOK, OnOK)
        COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
    END_MSG_MAP()
    
    LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnOK(WORD, WORD, HWND, BOOL&);
    LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
};

// --------------------------------------------------------------------------
// MAIN DIALOG CLASS
// --------------------------------------------------------------------------
class CMainDlg : public CDialogImpl<CMainDlg>
{
public:
	CMainDlg();
	~CMainDlg();

	enum { IDD = IDD_MAINDLG };

    // --- COLOR BRUSHES FOR RESULT INDICATION ---
    HBRUSH hBrushGreen;
    HBRUSH hBrushRed;
    HBRUSH hBrushYellow;
    HBRUSH hBrushWhite;
    HBRUSH hBrushLightBlue;

    // --- SCANNER HANDLES ---
	HANDLE hDcd;
	DWORD reqID;
	HANDLE hEvents[DECODE_EVENT_COUNT];
	HANDLE hThread;
	
	// --- UI HANDLES ---
	HWND m_hWndManualDlg;

    // --- STATE VARIABLES ---
	volatile int isMatch;  // -1 = waiting (YELLOW), 0 = mismatch (RED), 1 = match (GREEN)
	int currentScan;       // 0 = waiting for first, 1 = waiting for second
	
	// --- OPTIONS ---
	BOOL m_bAudioEnabled;
	BOOL m_bLoggingEnabled;
	BOOL m_bAutoParse;

    // --- SESSION TRACKING ---
    CString m_strJobName;
    CString m_strProdLine;  // "Line1" or "Line2"

    // --- DATA STORAGE ---
	ParsedData scan1Data;
	ParsedData scan2Data;

	// Constants
	static const DWORD MIN_DISK_SPACE = 512 * 1024;

	BEGIN_MSG_MAP(CMainDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		
		// COLOR HANDLERS
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnCtlColorEdit)

		COMMAND_ID_HANDLER(IDCANCEL, OnExit)
		COMMAND_ID_HANDLER(IDC_SCAN, OnClickedScan)
		COMMAND_ID_HANDLER(IDC_BTN_MANUAL, OnClickedManual)
        
        // MENU BUTTON HANDLERS (popup menu triggers)
        COMMAND_ID_HANDLER(IDC_BTN_FILE, OnMenuButton)
        COMMAND_ID_HANDLER(IDC_BTN_OPTIONS, OnMenuButton)
        
        // MENU ITEM HANDLERS
		COMMAND_ID_HANDLER(ID_OPTS_SOUND, OnToggleSound)
		COMMAND_ID_HANDLER(ID_OPTS_LOGGING, OnToggleLogging)
		COMMAND_ID_HANDLER(ID_OPTS_AUTOPARSE, OnToggleAutoParse)
		COMMAND_ID_HANDLER(ID_OPTS_VIEWLOG, OnViewLog)
		COMMAND_ID_HANDLER(ID_OPTS_FLUSH, OnMenuFlush)
		COMMAND_ID_HANDLER(ID_OPTS_NEWSESSION, OnNewSession)
		COMMAND_ID_HANDLER(ID_OPTS_EXIT, OnExit)
	END_MSG_MAP()

    // --- FUNCTION PROTOTYPES ---
	LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
	LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&);
    
    // Coloring
    LRESULT OnCtlColorStatic(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT OnCtlColorEdit(UINT, WPARAM, LPARAM, BOOL&);

    // Actions
	LRESULT OnExit(WORD, WORD, HWND, BOOL&);
	LRESULT OnClickedScan(WORD, WORD, HWND, BOOL&);
	LRESULT OnClickedManual(WORD, WORD, HWND, BOOL&);
    
    // Menu Buttons (trigger popup menus)
    LRESULT OnMenuButton(WORD, WORD, HWND, BOOL&);
    
    // Menu Item Actions
    LRESULT OnToggleSound(WORD, WORD, HWND, BOOL&);
    LRESULT OnToggleLogging(WORD, WORD, HWND, BOOL&);
    LRESULT OnToggleAutoParse(WORD, WORD, HWND, BOOL&);
    LRESULT OnViewLog(WORD, WORD, HWND, BOOL&);
    LRESULT OnMenuFlush(WORD, WORD, HWND, BOOL&);
    LRESULT OnNewSession(WORD, WORD, HWND, BOOL&);

    // Core Logic
	void ProcessScanData(CString rawData); 
	ParsedData ParseBarcodeSmart(CString raw);
	CString FormatDisplayString(ParsedData &data);
	void WriteLogToCSV(ParsedData s1, ParsedData s2, CString status);
	BOOL FlushLogToNetwork();
	BOOL IsDiskSpaceLow();
	CString GetLogPath();
    CString AutoDetectJob();  // Auto-detect job from network paths
    
    // Scanner
	void OnDcdScan(void);
	void OnDcdTimeout(void);
    
    // Helpers
    void Cleanup(void);
    void PlayWaveResource(UINT id);
    static void DecodeEventListenerThread(CMainDlg *p);
};

extern CMainDlg mainDlg;

#endif //__MAINDLG_H_