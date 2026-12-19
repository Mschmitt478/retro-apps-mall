#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wininet.h>
#include <wchar.h>
#include <string.h>
#include "catalog.h"

#define HOST L"192.168.77.1"
#define PORT 8080
#define STORE_URL L"http://192.168.77.1:8080/"
#define LIMIT_FILE (512UL * 1024UL * 1024UL)
#define DONE_MSG (WM_APP+1)
#define ID_SEARCH 101
#define ID_SHELF 102
#define ID_RESULTS 103
#define ID_REFRESH 104
#define ID_DOWNLOAD 105
#define ID_FOLDER 106
#define ID_WEB 107
#define ID_ABOUT 108
#define ID_EXIT 109
#define ID_FIND 110

typedef struct {
    HWND parent;
    int download;
    DWORD bytes;
    Catalog *catalog;
    WCHAR path[MAX_PATH];
    WCHAR msg[256];
    WCHAR filename[MAX_FILENAME+1];
} Task;
static HWND win, title, subtitle, searchLabel, search, shelves, results, detail, desc, state;
static HWND refreshBtn, downloadBtn, folderBtn, webBtn, status;
static Catalog catalog;
static HINSTANCE instance;
static HFONT heading, controls;
static WCHAR folder[MAX_PATH];
static int busy, filling, shelf, selected=-1, shelfCount;
static int saved[MAX_APPS];
static WCHAR categories[MAX_APPS][96];

static void text(WCHAR *out, int n, const char *s) {
    if (!MultiByteToWideChar(CP_UTF8,0,s,-1,out,n)) out[0]=0;
}
static void addr_status(PCWSTR value) { SendMessageW(status,SB_SETTEXTW,0,(LPARAM)value); }
static int path_for(WCHAR *out,const char *name) {
    size_t n=wcslen(folder);
    if (!folder[0] || !mall_filename(name) || n+strlen(name)+1>=MAX_PATH) return 0;
    lstrcpyW(out,folder); out[n++]=L'\\';
    text(out+n,MAX_PATH-(int)n,name);
    return out[n]!=0;
}
static int download_folder(int create) {
    WCHAR base[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,SHGFP_TYPE_CURRENT,base))) return 0;
    if (wcslen(base)+25>=MAX_PATH) return 0;
    lstrcpyW(folder,base);
    lstrcatW(folder,L"\\Retro Apps Downloads");
    if (create && !CreateDirectoryW(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) return 0;
    return 1;
}
static void sync_saved(void) {
    int i;
    WCHAR path[MAX_PATH];
    for(i=0;i<catalog.n;i++) {
        DWORD attr;
        saved[i]=path_for(path,catalog.apps[i].filename) &&
                (attr=GetFileAttributesW(path))!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_DIRECTORY);
    }
}
static void busy_ui(int value) {
    busy=value;
    EnableWindow(refreshBtn,!busy);
    EnableMenuItem(GetMenu(win), ID_REFRESH, MF_BYCOMMAND|(busy?MF_GRAYED:MF_ENABLED));
    EnableWindow(downloadBtn,!busy && selected>=0 && catalog.apps[selected].available && !saved[selected]);
}
static int search_has(const char *field,const WCHAR *query) {
    WCHAR value[512];
    text(value,512,field);
    CharLowerBuffW(value,(DWORD)lstrlenW(value));
    return wcsstr(value,query)!=NULL;
}
static void app_details(void) {
    if (selected>=0) {
        App *a=&catalog.apps[selected];
        WCHAR name[128], version[40], out[240], description[512], category[96];
        text(name,128,a->name); text(version,40,a->version); text(description,512,a->description);
        text(category,96,a->category);
        _snwprintf(out,239,L"%ls %ls",name,version); out[239]=0;
        SetWindowTextW(detail,out);
        SetWindowTextW(desc,description);
        _snwprintf(out,239,L"%ls  |  %ls",category,saved[selected]?L"Saved to My Documents":
                   a->available?L"Available from Booty Bay":L"Installer not staged");
        out[239]=0; SetWindowTextW(state,out);
    } else {
        SetWindowTextW(detail,L"No app selected");
        SetWindowTextW(desc,L"Choose an app to see its details.");
        SetWindowTextW(state,L"");
    }
    busy_ui(busy);
}
static void table_cell(int row,int col,WCHAR *value) {
    LVITEMW item;
    ZeroMemory(&item,sizeof(item)); item.iSubItem=col; item.pszText=value;
    SendMessageW(results,LVM_SETITEMTEXTW,(WPARAM)row,(LPARAM)&item);
}
static void render(void) {
    WCHAR query[140], name[128], version[40], year[16], category[96];
    int i,row=0,chosen=-1,appIndex=-1;
    GetWindowTextW(search,query,140);
    CharLowerBuffW(query,(DWORD)lstrlenW(query));
    filling=1;
    SendMessageW(results,WM_SETREDRAW,FALSE,0);
    ListView_DeleteAllItems(results);
    for (i=0;i<catalog.n;i++) {
        LVITEMW item;
        App *a=&catalog.apps[i];
        if (shelf==1 && !saved[i]) continue;
        if (shelf>1) {
            text(category,96,a->category);
            if (lstrcmpiW(categories[shelf-2],category)) continue;
        }
        if (*query && !search_has(a->name,query) && !search_has(a->description,query) &&
            !search_has(a->year,query) && !search_has(a->category,query)) continue;
        text(name,128,a->name); text(version,40,a->version); text(year,16,a->year);
        ZeroMemory(&item,sizeof(item));
        item.mask=LVIF_TEXT|LVIF_PARAM; item.iItem=row; item.pszText=name; item.lParam=i;
        if (SendMessageW(results,LVM_INSERTITEMW,0,(LPARAM)&item)==-1) break;
        table_cell(row,1,version); table_cell(row,2,year);
        table_cell(row,3,saved[i]?L"Saved":a->available?L"Available":L"Not staged");
        if (row==0) { chosen=row; appIndex=i; }
        if (selected==i) { chosen=row; appIndex=i; }
        row++;
    }
    selected=appIndex;
    if (chosen>=0) {
        ListView_SetItemState(results,chosen,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
        ListView_EnsureVisible(results,chosen,FALSE);
    }
    SendMessageW(results,WM_SETREDRAW,TRUE,0);
    InvalidateRect(results,NULL,TRUE);
    filling=0;
    app_details();
}
static void build_shelves(void) {
    int i,j;
    shelfCount=0; shelf=0;
    SendMessageW(shelves,LB_RESETCONTENT,0,0);
    SendMessageW(shelves,LB_ADDSTRING,0,(LPARAM)L"All Apps");
    SendMessageW(shelves,LB_ADDSTRING,0,(LPARAM)L"Downloaded");
    for (i=0;i<catalog.n;i++) {
        WCHAR name[96]; text(name,96,catalog.apps[i].category);
        for(j=0;j<shelfCount;j++) if (!lstrcmpiW(categories[j],name)) break;
        if(j!=shelfCount) continue;
        lstrcpyW(categories[shelfCount++],name);
        SendMessageW(shelves,LB_ADDSTRING,0,(LPARAM)name);
    }
    SendMessageW(shelves,LB_SETCURSEL,0,0);
}

static void os_error(Task *t,PCWSTR step,DWORD code) {
    _snwprintf(t->msg,255,L"%ls (Windows error %lu).",step,(unsigned long)code); t->msg[255]=0;
}
static HINTERNET http_begin(Task *t,PCWSTR url,HINTERNET *session,HINTERNET *conn,DWORD *len) {
    DWORD timeout=6000, receive=12000, code=0, size=sizeof(DWORD);
    HINTERNET request;
    *session=InternetOpenW(L"Retro Apps Mall/0.3",INTERNET_OPEN_TYPE_DIRECT,NULL,NULL,0);
    if(!*session) { os_error(t,L"Could not initialize LAN connection",GetLastError());return NULL; }
    InternetSetOptionW(*session,INTERNET_OPTION_CONNECT_TIMEOUT,&timeout,sizeof(timeout));
    InternetSetOptionW(*session,INTERNET_OPTION_SEND_TIMEOUT,&timeout,sizeof(timeout));
    InternetSetOptionW(*session,INTERNET_OPTION_RECEIVE_TIMEOUT,&receive,sizeof(receive));
    *conn=InternetConnectW(*session,HOST,PORT,NULL,NULL,INTERNET_SERVICE_HTTP,0,0);
    if(!*conn) { os_error(t,L"Could not reach the R210",GetLastError());return NULL; }
    request=HttpOpenRequestW(*conn,L"GET",url,L"HTTP/1.0",NULL,NULL,
        INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE|INTERNET_FLAG_NO_AUTO_REDIRECT|
        INTERNET_FLAG_NO_COOKIES|INTERNET_FLAG_NO_AUTH|INTERNET_FLAG_NO_UI,0);
    if (!request) { os_error(t,L"Could not open the catalog connection",GetLastError()); return NULL; }
    if (!HttpSendRequestW(request,NULL,0,NULL,0)) {
        os_error(t,L"No reply from the R210; check the retro LAN",GetLastError()); goto fail;
    }
    if (!HttpQueryInfoW(request,HTTP_QUERY_STATUS_CODE|HTTP_QUERY_FLAG_NUMBER,&code,&size,NULL) || code!=200) {
        _snwprintf(t->msg,255,L"R210 returned HTTP %lu; check the web storefront.",(unsigned long)code);
        t->msg[255]=0;goto fail;
    }
    size=sizeof(DWORD);
    if(!HttpQueryInfoW(request,HTTP_QUERY_CONTENT_LENGTH|HTTP_QUERY_FLAG_NUMBER,len,&size,NULL) || !*len) {
        lstrcpyW(t->msg,L"The server did not supply a file size."); goto fail;
    }
    return request;
fail:
    InternetCloseHandle(request);
    return NULL;
}
static DWORD WINAPI worker(LPVOID arg) {
    Task *t=(Task *)arg;
    HINTERNET session=NULL, conn=NULL, req=NULL;
    HANDLE file=INVALID_HANDLE_VALUE;
    WCHAR url[160], scratch[MAX_PATH]={0}, target[MAX_PATH];
    DWORD len=0,total=0,got=0,wrote=0;
    char *xml=NULL;
    char chunk[16384];
    if(t->download) {
        lstrcpyW(url,L"/downloads/"); lstrcatW(url,t->filename);
        lstrcpyW(target,t->path); lstrcatW(target,L"\\"); lstrcatW(target,t->filename);
        if(GetFileAttributesW(target)!=INVALID_FILE_ATTRIBUTES) {
            lstrcpyW(t->msg,L"That installer is already saved. No file was changed."); goto done;
        }
    } else lstrcpyW(url,L"/catalog.xml");
    req=http_begin(t,url,&session,&conn,&len);
    if(!req) goto done;
    if(len>(t->download?LIMIT_FILE:MAX_XML)) { lstrcpyW(t->msg,L"The file is too large for this client."); goto done; }
    if(t->download) {
        if(!GetTempFileNameW(t->path,L"ram",0,scratch)) {
            os_error(t,L"Could not create a file in My Documents",GetLastError());goto done;
        }
        file=CreateFileW(scratch,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(file==INVALID_HANDLE_VALUE) { os_error(t,L"Could not write to My Documents",GetLastError());goto done; }
    } else {
        xml=HeapAlloc(GetProcessHeap(),0,len+1);
        if(!xml) { lstrcpyW(t->msg,L"Not enough memory to load the catalog.");goto done; }
    }
    for (;;) {
        if(!InternetReadFile(req,chunk,sizeof(chunk),&got)) { os_error(t,L"Download interrupted",GetLastError());goto done; }
        if(!got) break;
        if(got>len-total) { lstrcpyW(t->msg,L"The data exceeded its advertised size.");goto done; }
        if(t->download) {
            if(!WriteFile(file,chunk,got,&wrote,NULL)||wrote!=got) { os_error(t,L"Could not write the entire download",GetLastError());goto done; }
        } else memcpy(xml+total,chunk,got);
        total+=got;
    }
    if(total!=len) { lstrcpyW(t->msg,L"Incomplete download. Try again.");goto done; }
    if(t->download) {
        CloseHandle(file); file=INVALID_HANDLE_VALUE;
        if(!MoveFileW(scratch,target)) { os_error(t,L"Could not save the file (existing downloads are never overwritten)",GetLastError());goto done; }
        scratch[0]=0; t->bytes=total;
        lstrcpyW(t->msg,L"Saved to My Documents > Retro Apps Downloads. Nothing was installed.");
    } else {
        Catalog *parsed=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Catalog));
        xml[len]=0;
        if(!parsed || memchr(xml,0,len) || !mall_parse(xml,parsed)) {
            if(parsed) HeapFree(GetProcessHeap(),0,parsed);
            lstrcpyW(t->msg,L"The R210 catalog could not be read. Try the Web Store.");goto done;
        }
        t->catalog=parsed;
    }
done:
    if(file!=INVALID_HANDLE_VALUE) CloseHandle(file);
    if(*scratch) DeleteFileW(scratch);
    if(xml) HeapFree(GetProcessHeap(),0,xml);
    if(req) InternetCloseHandle(req);
    if(conn) InternetCloseHandle(conn);
    if(session) InternetCloseHandle(session);
    if (!PostMessageW(t->parent,DONE_MSG,0,(LPARAM)t)) {
        if(t->catalog) HeapFree(GetProcessHeap(),0,t->catalog);
        HeapFree(GetProcessHeap(),0,t);
    }
    return 0;
}
static void start_job(int download) {
    HANDLE thread;
    Task *t;
    if(busy) return;
    if(download && (selected<0 || !catalog.apps[selected].available || saved[selected])) return;
    if(download && !download_folder(1)) { addr_status(L"Could not open My Documents.");return; }
    if(download) {
        WCHAR target[MAX_PATH];
        if(!path_for(target,catalog.apps[selected].filename)) { addr_status(L"The destination path is too long.");return; }
    }
    t=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Task));
    if(!t) { addr_status(L"Not enough memory.");return; }
    t->parent=win;t->download=download;
    if(download) {
        lstrcpyW(t->path,folder);
        text(t->filename,MAX_FILENAME+1,catalog.apps[selected].filename);
    }
    busy_ui(1);
    addr_status(download?L"Downloading from Booty Bay...":L"Connecting to 192.168.77.1:8080...");
    thread=CreateThread(NULL,0,worker,t,0,NULL);
    if(thread) CloseHandle(thread);
    else { HeapFree(GetProcessHeap(),0,t);busy_ui(0);addr_status(L"Could not start the download task."); }
}
static HWND control(PCWSTR cls,PCWSTR label,DWORD style,DWORD ex,int id) {
    HWND h=CreateWindowExW(ex,cls,label,WS_CHILD|WS_VISIBLE|style,0,0,10,10,
                          win,(HMENU)(INT_PTR)id,instance,NULL);
    if(h) SendMessageW(h,WM_SETFONT,(WPARAM)controls,TRUE);
    return h;
}
static void col(int i,PCWSTR name,int width) {
    LVCOLUMNW v;
    ZeroMemory(&v,sizeof(v));v.mask=LVCF_TEXT|LVCF_WIDTH;v.pszText=(LPWSTR)name;v.cx=width;
    SendMessageW(results,LVM_INSERTCOLUMNW,i,(LPARAM)&v);
}
static void layout(int width,int height) {
    int side=152,left=176,right=width-left-12;
    int details=height-150, listHeight=details-92;
    if(right<20 || listHeight<20) return;
    MoveWindow(title,12,9,width-24,25,TRUE);
    MoveWindow(subtitle,14,37,width-28,19,TRUE);
    MoveWindow(searchLabel,left,65,41,21,TRUE);
    MoveWindow(search,left+42,62,right-139,23,TRUE);
    MoveWindow(refreshBtn,width-101,62,89,23,TRUE);
    MoveWindow(shelves,12,92,side,listHeight,TRUE);
    MoveWindow(results,left,92,right,listHeight,TRUE);
    ListView_SetColumnWidth(results,0,right-249);
    MoveWindow(detail,left,details+9,right,22,TRUE);
    MoveWindow(desc,left,details+33,right,34,TRUE);
    MoveWindow(state,left,details+72,right,19,TRUE);
    MoveWindow(downloadBtn,left,details+93,94,25,TRUE);
    MoveWindow(folderBtn,left+102,details+93,112,25,TRUE);
    MoveWindow(webBtn,left+222,details+93,95,25,TRUE);
    SendMessageW(status,WM_SIZE,0,0);
}
static void make_menu(void) {
    HMENU menu=CreateMenu(), file=CreatePopupMenu(), view=CreatePopupMenu(), help=CreatePopupMenu();
    AppendMenuW(file,MF_STRING,ID_FOLDER,L"Open &Downloads");
    AppendMenuW(file,MF_STRING,ID_WEB,L"Open &Web Store");
    AppendMenuW(file,MF_SEPARATOR,0,NULL);
    AppendMenuW(file,MF_STRING,ID_EXIT,L"E&xit");
    AppendMenuW(view,MF_STRING,ID_REFRESH,L"&Refresh\tF5");
    AppendMenuW(view,MF_STRING,ID_FIND,L"&Find\tCtrl+F");
    AppendMenuW(help,MF_STRING,ID_ABOUT,L"&About Retro Apps Mall");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)file,L"&File");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)view,L"&View");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)help,L"&Help");
    SetMenu(win,menu);
}
static void initial_ui(void) {
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_LISTVIEW_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);
    controls=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    heading=CreateFontW(-19,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,0,0,L"Tahoma");
    make_menu();
    title=control(L"STATIC",L"Retro Apps Mall",SS_LEFT,0,0);
    if(heading) SendMessageW(title,WM_SETFONT,(WPARAM)heading,TRUE);
    subtitle=control(L"STATIC",L"Booty Bay Software Archive   |   Windows XP Edition",SS_LEFT,0,0);
    searchLabel=control(L"STATIC",L"&Find:",SS_LEFT,0,0);
    search=control(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE,ID_SEARCH);
    SendMessageW(search,EM_SETLIMITTEXT,139,0);
    refreshBtn=control(L"BUTTON",L"&Refresh",WS_TABSTOP|BS_PUSHBUTTON,0,ID_REFRESH);
    shelves=control(L"LISTBOX",L"",WS_TABSTOP|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_VSCROLL,WS_EX_CLIENTEDGE,ID_SHELF);
    results=control(WC_LISTVIEWW,L"",WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,
                    WS_EX_CLIENTEDGE,ID_RESULTS);
    ListView_SetExtendedListViewStyle(results,LVS_EX_FULLROWSELECT);
    col(0,L"Application",210);col(1,L"Version",74);col(2,L"Year",60);col(3,L"Status",105);
    detail=control(L"STATIC",L"",SS_LEFT,0,0);
    if(heading) SendMessageW(detail,WM_SETFONT,(WPARAM)heading,TRUE);
    desc=control(L"STATIC",L"",SS_LEFT,0,0);
    state=control(L"STATIC",L"",SS_LEFT,0,0);
    downloadBtn=control(L"BUTTON",L"&Download",WS_TABSTOP|BS_PUSHBUTTON,0,ID_DOWNLOAD);
    folderBtn=control(L"BUTTON",L"Open Do&wnloads",WS_TABSTOP|BS_PUSHBUTTON,0,ID_FOLDER);
    webBtn=control(L"BUTTON",L"We&b Store",WS_TABSTOP|BS_PUSHBUTTON,0,ID_WEB);
    status=control(STATUSCLASSNAMEW,L"",SBARS_SIZEGRIP,0,0);
    download_folder(0);build_shelves();render();start_job(0);
}
static LRESULT CALLBACK window_proc(HWND h,UINT m,WPARAM w,LPARAM l) {
    switch(m) {
    case WM_CREATE: win=h;initial_ui();return 0;
    case WM_SIZE:
        if(w!=SIZE_MINIMIZED) layout(LOWORD(l),HIWORD(l));
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mi=(MINMAXINFO *)l;mi->ptMinTrackSize.x=660;mi->ptMinTrackSize.y=420;return 0;
    }
    case WM_COMMAND:
        switch(LOWORD(w)) {
        case ID_SEARCH: if(HIWORD(w)==EN_CHANGE) render();return 0;
        case ID_SHELF:
            if(HIWORD(w)==LBN_SELCHANGE) {
                shelf=(int)SendMessageW(shelves,LB_GETCURSEL,0,0);
                if(shelf==LB_ERR) shelf=0;
                render();
            }
            return 0;
        case ID_REFRESH: start_job(0);return 0;
        case ID_DOWNLOAD: start_job(1);return 0;
        case ID_FOLDER:
            if(download_folder(1)) {
                if((INT_PTR)ShellExecuteW(h,L"open",folder,NULL,NULL,SW_SHOWNORMAL)<=32)
                    addr_status(L"Could not open the downloaded files folder.");
            } else addr_status(L"Could not find My Documents.");
            return 0;
        case ID_WEB:
            if((INT_PTR)ShellExecuteW(h,L"open",STORE_URL,NULL,NULL,SW_SHOWNORMAL)<=32)
                addr_status(L"Open http://192.168.77.1:8080/ in your browser.");
            return 0;
        case ID_FIND: SetFocus(search);SendMessageW(search,EM_SETSEL,0,-1);return 0;
        case ID_ABOUT:
            MessageBoxW(h,L"Retro Apps Mall 0.3\nBooty Bay Software Archive\n\n"
                 L"Native Windows XP x86 client. Downloads are saved but never run.\n"
                 L"Server: 192.168.77.1:8080 (isolated LAN only).",L"About Retro Apps Mall",MB_OK|MB_ICONINFORMATION);
            return 0;
        case ID_EXIT: SendMessageW(h,WM_CLOSE,0,0);return 0;
        }
        break;
    case WM_NOTIFY:
        if(!filling && ((NMHDR *)l)->hwndFrom==results && ((NMHDR *)l)->code==LVN_ITEMCHANGED) {
            NMLISTVIEW *v=(NMLISTVIEW *)l;
            if((v->uChanged&LVIF_STATE) && (v->uNewState&LVIS_SELECTED) && v->lParam>=0 && v->lParam<catalog.n) {
                selected=(int)v->lParam;app_details();
            }
        }
        return 0;
    case DONE_MSG: {
        WCHAR msg[128];
        Task *t=(Task *)l;
        if(t->catalog) {
            int available=0,i;
            memcpy(&catalog,t->catalog,sizeof(catalog));
            HeapFree(GetProcessHeap(),0,t->catalog);
            selected=-1;
            build_shelves();
            for(i=0;i<catalog.n;i++) if(catalog.apps[i].available) available++;
            _snwprintf(msg,127,L"Connected to Booty Bay. %d of %d apps available.",available,catalog.n); msg[127]=0;
            addr_status(msg);
        } else addr_status(t->msg);
        HeapFree(GetProcessHeap(),0,t);
        sync_saved();busy_ui(0);render();
        return 0;
    }
    case WM_CLOSE:
        if(busy) addr_status(L"Please wait for the current connection or download to finish.");
        else DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if(heading) DeleteObject(heading);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE app,HINSTANCE prev,LPSTR cmd,int show) {
    WNDCLASSEXW wc;
    HWND h;
    MSG msg;
    ACCEL keys[]={{FVIRTKEY,VK_F5,ID_REFRESH},{FVIRTKEY|FCONTROL,'F',ID_FIND}};
    HACCEL acc;
    int result;
    (void)prev;(void)cmd;
    instance=app;ZeroMemory(&wc,sizeof(wc));wc.cbSize=sizeof(wc);wc.lpfnWndProc=window_proc;
    wc.hInstance=app;wc.lpszClassName=L"BootyBayRetroAppsMall";
    wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    wc.hIcon=LoadIconW(app,MAKEINTRESOURCEW(101));wc.hIconSm=wc.hIcon;
    wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    if(!RegisterClassExW(&wc)) return 1;
    h=CreateWindowExW(0,wc.lpszClassName,L"Retro Apps Mall",WS_OVERLAPPEDWINDOW,
                    CW_USEDEFAULT,CW_USEDEFAULT,740,480,NULL,NULL,app,NULL);
    if(!h) return 1;
    acc=CreateAcceleratorTableW(keys,sizeof(keys)/sizeof(keys[0]));
    ShowWindow(h,show);UpdateWindow(h);
    while((result=GetMessageW(&msg,NULL,0,0))>0) {
        if(acc && TranslateAcceleratorW(h,acc,&msg)) continue;
        if(IsDialogMessageW(h,&msg)) continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(acc) DestroyAcceleratorTable(acc);
    return result<0?1:(int)msg.wParam;
}
