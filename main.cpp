#include <windows.h>
#include <shellapi.h>
#include <gdiplus.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>

// Btw pri vsakem vrsta podatka ali spremenljivka ko imata w (stringw) v win32 omogča utf-16 (Wide-character) pisavo https://learn.microsoft.com/en-us/windows/win32/midl/wchar-t

// hwnd: ročaj okna (katero okno prejme sporočilo)
// umsg: ID sporočila (kaj se dogaja, npr. klik, premik)
// wparam: dodatni podatki o dogodku (npr. ID pritisnjenega gumba)
// lparam: podrobni podatki o dogodku (npr. koordinate miške)

#define idgumbnovica 101
#define idgumbpotrdi 102
#define idvnosgeslo 103
#define idgumbnamizje 1001
#define idbtnrun 201

 //za uporabo GDI+ knjižnice
ULONG_PTR gdiplustoken;

struct sqlblock{
    RECT rect; //definira pravokotnik s koordinatami  zgornjega levega in spodnjega desnega vogala https://learn.microsoft.com/en-us/windows/win32/api/windef/ns-windef-rect
    std::string text;
};

std::vector<sqlblock> sqlblocks;

std::wstring utf8towide(const std::string& str){ // Pretvorba niza iz UTF-8  v široke znake (std::wstring)
    if(str.empty())
        return L""; //Dobra praksa za utf-16 za dolge dolžine besedila

    int sizeneeded=MultiByteToWideChar(CP_UTF8,0,&str[0],(int)str.size(),NULL,0);  // Izračun potrebne velikosti in dejanska pretvorba za pravilen prikaz šumnikov
    std::wstring wstrto(sizeneeded,0);
    MultiByteToWideChar(CP_UTF8,0,&str[0],(int)str.size(),&wstrto[0],sizeneeded);
    return wstrto;
}

//okno za vpis gesla
LRESULT CALLBACK passwordproc(HWND hwnd,UINT umsg,WPARAM wparam,LPARAM lparam){
    switch(umsg){ //
        case WM_CREATE:{ //  narediti za vnos polja za gumbe
            CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_PASSWORD,
                50,40,200,25,hwnd,(HMENU)idvnosgeslo,NULL,NULL);
            CreateWindowExW(0,L"BUTTON",L"POTRDI",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,
                100,80,100,30,hwnd,(HMENU)idgumbpotrdi,NULL,NULL);
            break;
        }
        case WM_COMMAND:{
            if(LOWORD(wparam)==idgumbpotrdi){
                wchar_t vpisano[100];
                GetDlgItemTextW(hwnd,idvnosgeslo,vpisano,100);
                if(wcscmp(vpisano,L"151097311")==0){ //pregled vnosa gesla
                    system("taskkill /F /IM python.exe /T");  // zapre vse procese od python taskkill - Prekenite od Task Manager F-force IM-image name T- tree
                    DestroyWindow(hwnd);
                    PostQuitMessage(0);
                }else{
                    MessageBoxW(hwnd,L"Napačno geslo!",L"Napaka",MB_OK|MB_ICONERROR); // okno z obvestilom o napačnem geslu in ikono napake če vas zanima kaj naredi MB_OK|MB_ICONERROR - https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messagebox
                }
            }
            break;
        }
        case WM_CLOSE:DestroyWindow(hwnd);
            break;
        default:
            return DefWindowProcW(hwnd,umsg,wparam,lparam); //Ta funkcija zagotavlja, da se obdela vsako sporočilo, če še nisamo nič kliknili in itd. https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-defwindowprocw
    }
    return 0;
}

LRESULT CALLBACK databaseproc(HWND hwnd,UINT umsg,WPARAM wparam,LPARAM lparam){
    static HWND hcombo,hbtnrun; // Ročaja za spustni seznam in gumb za zagon iskanja
    static POINT lastmouse; // Shranjuje zadnje koordinate miške za izračun premika
    static int draggingidx=-1; // Indeks kocke (-1 pomeni nobene)
    static std::vector<std::string> uniquelabels={"Išči","iz podatkov","konec","Moški","Ženska","Slovenija","Hrvaška","Srbija","Albanija","BiH","Italija","Avstrija",
        "Programer","Inženir","Prodajalec","Zdravnik","Učitelj","Računovodja","Električar","Voznik","Športnik","Arhitekt","Kolesar","Pevka","Igralec","Kmet","Slikar","Natakar","Mesar", //"ukazi" CC
        "Politik","Brezposeln","Upokojenec","Varnostnik","Vratar","Direktor","Menedžer","Skakalec","Skladatelj","Pravnica","Plezalka","Trener","Model","Veterinar",
        "Višina >","Višina <","150","160","165","170","175","180","185","190","200"};
    switch(umsg){
        case WM_CREATE:{
            hcombo=CreateWindowExW(0,L"COMBOBOX",NULL,WS_CHILD|WS_VISIBLE|CBS_DROPDOWN|WS_VSCROLL,
                20,70,825,400,hwnd,NULL,NULL,NULL); // Ustvari seznam (combobox kot pri VBA)
            HFONT hfontcombo=CreateFontW(16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_OUTLINE_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH|FF_MODERN,L"Consolas"); // Ustvari pisavo Consolas s pomočjo Gemmini
            SendMessageW(hcombo,WM_SETFONT,(WPARAM)hfontcombo,TRUE); // Dovolenje za pisavo na spustnem seznamu
            hbtnrun=CreateWindowExW(0,L"BUTTON",L"ZAŽENI",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,
                365,580,120,42,hwnd,(HMENU)idbtnrun,NULL,NULL); //gumb za zagon
            sqlblocks.clear(); // Počisti spustni seznam  ob ponovnem zagonu okna (tu za spustni seznam dokementacija) https://learn.microsoft.com/en-us/windows/win32/controls/combo-boxes

            // Porazdeli iskalne kocke v mrežo (9 stolpcev) in jih doda v seznam za izris
            for(int i=0;i<(int)uniquelabels.size();i++){
                sqlblock b;
                int row=i/9;
                int col=i%9;
                b.rect={10+(col*95),110+(row*48),100+(col*95),152+(row*48)};
                b.text=uniquelabels[i];
                sqlblocks.push_back(b);
            }
            break;
        }
            /* * LOGIKA CC: (z moojim besedam je gemini lepo razložu)
 * * 1. PRIPRAVA: Ob kliku na gumb "ZAŽENI" program najprej počisti prejšnje rezultate v hcombo (spustni seznam).
 * * 2. PARSIRANJE KODNE VRSTICE:
 * - Program preišče vse kocke (sqlblocks) in izbere tiste, ki so spuščene v spodnji del okna (y > 450).
 * - Te kocke nato razvrsti (std::sort) od leve proti desni glede na njihov položaj X.
 * - Tako dobi zaporedje ukazov (npr. "Išči" -> "Moški" -> "Slovenija" -> "iz podatkov" -> "konec").
 * * 3. SINTAKTIČNA ANALIZA (Preverjanje pravilnosti "kode"):
 * - Preveri, ali se program začne z "Išči", konča s "konec" in vsebuje ključni del "iz podatkov".
 * - Če kateri od teh elementov manjka ali so v napačnem vrstnem redu, uporabniku v hcombo izpiše
 * specifično napako (npr. "koda se ne more končati ker nima konca").
 * * 4. EKSTRAKCIJA FILTROV:
 * - Vse kocke, ki se nahajajo med ukazom "Išči" in "iz podatkov", program shrani kot FILTRE.
 * - To so kriteriji, po katerih bomo iskali (npr. poklic, država ali spol).
 * * 5. ISKANJE V CSV DATOTEKI:
 * - Odpre se database.csv in se bere vrstico po vrstico.
 * - Za vsako osebo v bazi program preveri, ali njeni podatki (država, spol, poklic...)
 * ustrezajo VSEM izbranim vizualnim filtrom.
 * * 6. PRIKAZ REZULTATOV:
 * - Če oseba ustreza, se njeni podatki formatirajo v pregledno vrstico (z uporabo utf8towide
 * za pravilne šumnike) in dodajo v spustni seznam (hcombo).
 * - Če ni nobene ujemanja, izpiše "Ni zadetkov.".
 */
        case WM_COMMAND:{
            if(LOWORD(wparam)==idbtnrun){
                SendMessageW(hcombo,CB_RESETCONTENT,0,0);
                std::vector<sqlblock*> kockevkodi;

                for(auto& b:sqlblocks) {
                    if(b.rect.top>450)
                        kockevkodi.push_back(&b);
                }
                std::sort(kockevkodi.begin(),kockevkodi.end(),[](sqlblock* a,sqlblock* b) {
                    return a->rect.left<b->rect.left;
                });
                if(kockevkodi.empty())
                    break;
                bool imaisci=(kockevkodi.front()->text=="Išči");
                bool imakonec=(kockevkodi.back()->text=="konec");
                int idxizpodatkov=-1;
                for(int i=0;i<(int)kockevkodi.size();i++) {
                    if(kockevkodi[i]->text=="iz podatkov") {
                        idxizpodatkov=i;break;
                    }
                }
                if(!imaisci && idxizpodatkov!= -1 && imakonec) {
                    SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)L"koda nemora isakti");
                    break;
                }
                if(imaisci && idxizpodatkov==-1 && imakonec) {
                    SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)L"podatki se ne najdejo");
                    break;
                }
                if(imaisci && idxizpodatkov!=-1 && !imakonec) {
                    SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)L"koda se ne mora končati ker nima konca");
                    break;
                }
                if(!imaisci || !imakonec || idxizpodatkov==-1) {
                    SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)L"napačni program!");
                    break;
                }
                std::vector<std::string> filtri;

                for(int i=1;i<idxizpodatkov;i++) {
                    filtri.push_back(kockevkodi[i]->text);
                }
                std::ifstream file("C:/Users/user/CLionProjects/Informativec/desktop/database.csv");
                std::string line;bool najden=false;
                if(file.is_open()){
                    std::getline(file,line);
                    while(std::getline(file,line)){
                        std::stringstream ss(line);
                        std::string ime,pri,drz,vis,spo,pok,dav;
                        std::getline(ss,ime,',');std::getline(ss,pri,',');std::getline(ss,drz,',');
                        std::getline(ss,vis,',');std::getline(ss,spo,',');std::getline(ss,pok,',');std::getline(ss,dav,',');
                        bool ustrezaVsem=true;
                        for(auto& f:filtri){if(drz!=f && spo!=f && pok!=f && ime!=f && pri!=f) {
                            ustrezaVsem=false;
                            break;
                        }}
                        if(ustrezaVsem){
                            wchar_t buf[512];
                            swprintf(buf,512,L"%-12ls %-15ls %-15ls %-10ls %-10ls %-20ls %-15ls",utf8towide(ime).c_str(),utf8towide(pri).c_str(),utf8towide(drz).c_str(),utf8towide(vis+" cm").c_str(),utf8towide(spo).c_str(),utf8towide(pok).c_str(),utf8towide(dav).c_str());
                            SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)buf);
                            najden=true;
                        }
                    }
                    file.close();
                }
                if(!najden)SendMessageW(hcombo,CB_ADDSTRING,0,(LPARAM)L"Ni zadetkov.");
                SendMessageW(hcombo,CB_SETCURSEL,0,0);
            }
            break;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps;

            HDC hdc=BeginPaint(hwnd,&ps);

            RECT cr;GetClientRect(hwnd,&cr);

            HDC memdc=CreateCompatibleDC(hdc);

            HBITMAP membm=CreateCompatibleBitmap(hdc,cr.right,cr.bottom);

            SelectObject(memdc,membm);

            FillRect(memdc,&cr,(HBRUSH)(COLOR_WINDOW+1));

            RECT darkarea={0,450,cr.right,cr.bottom};

            HBRUSH darkbrush=CreateSolidBrush(RGB(30,30,30));

            FillRect(memdc,&darkarea,darkbrush);

            DeleteObject(darkbrush);

            HFONT hfonttable=CreateFontW(18,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,0,0,L"Consolas"); //pisava od gemini

            SelectObject(memdc,hfonttable);

            SetTextColor(memdc,RGB(0,0,150));SetBkMode(memdc,TRANSPARENT);

            Rectangle(memdc,15,35,845,68);

            TextOutW(memdc,20,42,L"Ime",3);TextOutW(memdc,105,42,L"Priimek",7);
            TextOutW(memdc,220,42,L"Država",6);TextOutW(memdc,335,42,L"Višina",6);
            TextOutW(memdc,415,42,L"Spol",4);TextOutW(memdc,495,42,L"Poklic",6);
            TextOutW(memdc,650,42,L"Davčna št.",10);

            HBRUSH blockbrush=CreateSolidBrush(RGB(225,225,225));

            for(auto& b:sqlblocks){
                FillRect(memdc,&b.rect,blockbrush);
                FrameRect(memdc,&b.rect,(HBRUSH)GetStockObject(BLACK_BRUSH));
                DrawTextW(memdc,utf8towide(b.text).c_str(),-1,&b.rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            }
            BitBlt(hdc,0,0,cr.right,cr.bottom,memdc,0,0,SRCCOPY);
            DeleteObject(blockbrush);
            DeleteObject(hfonttable);
            DeleteObject(membm);
            DeleteDC(memdc);
            EndPaint(hwnd,&ps);
            break;
        }
        case WM_LBUTTONDOWN:{
            POINT pt={LOWORD(lparam),HIWORD(lparam)};
            for(int i=(int)sqlblocks.size()-1;i>=0;i--){
                if(PtInRect(&sqlblocks[i].rect,pt)) {
                    draggingidx=i;lastmouse=pt;
                    SetCapture(hwnd);
                    break;
                }
            }
            break;
        }
        case WM_MOUSEMOVE:{
            if(draggingidx!=-1){
                POINT pt={LOWORD(lparam),HIWORD(lparam)};
                OffsetRect(&sqlblocks[draggingidx].rect,pt.x-lastmouse.x,pt.y-lastmouse.y);
                lastmouse=pt;
                InvalidateRect(hwnd,NULL,FALSE);
            }
            break;
        }
        case WM_LBUTTONUP:draggingidx=-1;ReleaseCapture();
            break;
        case WM_CLOSE:DestroyWindow(hwnd);
            break;
        default:
            return DefWindowProcW(hwnd,umsg,wparam,lparam);
    }
    return 0;
}

LRESULT CALLBACK desktopproc(HWND hwnd,UINT umsg,WPARAM wparam,LPARAM lparam){
    switch(umsg){
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC hdc=BeginPaint(hwnd,&ps);

            RECT rect;GetClientRect(hwnd,&rect);

            HDC memdc=CreateCompatibleDC(hdc);

            HBITMAP membm=CreateCompatibleBitmap(hdc,rect.right,rect.bottom);

            SelectObject(memdc,membm);

            Gdiplus::Graphics graphics(memdc);

            Gdiplus::SolidBrush bgbrush(Gdiplus::Color(255,0,120,215));

            graphics.FillRectangle(&bgbrush,0,0,rect.right,rect.bottom);

            Gdiplus::FontFamily fontfamily(L"Arial");

            Gdiplus::Font font(&fontfamily,10,Gdiplus::FontStyleRegular,Gdiplus::UnitPoint);

            Gdiplus::SolidBrush textbrush(Gdiplus::Color(255,255,255,255));

            Gdiplus::StringFormat format;format.SetAlignment(Gdiplus::StringAlignmentCenter);

            Gdiplus::Image imgnotepad(L"icon/notepad.png");

            if(imgnotepad.GetLastStatus()==Gdiplus::Ok)
                graphics.DrawImage(&imgnotepad,45,30,50,50);
            else {
                Gdiplus::SolidBrush err(Gdiplus::Color(100,255,255,255));
                graphics.FillRectangle(&err,45,30,50,50);
            }
            graphics.DrawString(L"beležka",-1,&font,Gdiplus::RectF(20,85,100,20),&format,&textbrush);

            Gdiplus::Image imgdb(L"icon/database.png");

            if(imgdb.GetLastStatus()==Gdiplus::Ok)
                graphics.DrawImage(&imgdb,145,30,50,50);
            else {
                Gdiplus::SolidBrush err(Gdiplus::Color(100,255,255,255));
                graphics.FillRectangle(&err,145,30,50,50);
            }

            graphics.DrawString(L"prebivalci",-1,&font,Gdiplus::RectF(120,85,100,20),&format,&textbrush);

            BitBlt(hdc,0,0,rect.right,rect.bottom,memdc,0,0,SRCCOPY);

            DeleteObject(membm);DeleteDC(memdc);EndPaint(hwnd,&ps);
            break;
        }
        case WM_LBUTTONDBLCLK:{
            int x=LOWORD(lparam);
            int y=HIWORD(lparam);
            if(x>=45 && x<=95 && y>=30 && y<=80)
                ShellExecuteW(NULL,L"open",L"desktop\\notepad.txt",NULL,NULL,SW_SHOWNORMAL);
            if(x>=145 && x<=195 && y>=30 && y<=80)
                CreateWindowExW(0,L"DatabaseWindowClass",L"Sistemska baza: Prebivalci",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
                    100,100,880,650,hwnd,NULL,GetModuleHandle(NULL),NULL);
            break;
        }
        case WM_CLOSE: {
            DestroyWindow(hwnd);
            break;
        }
        default:
            return DefWindowProcW(hwnd,umsg,wparam,lparam);
    }
    return 0;
}

LRESULT CALLBACK windowproc(HWND hwnd,UINT umsg,WPARAM wparam,LPARAM lparam){
    switch(umsg){
        case WM_CREATE:{
            CreateWindowExW(0,L"BUTTON",L"Novica",WS_VISIBLE|WS_CHILD|BS_DEFPUSHBUTTON,
                300,200,200,50,hwnd,(HMENU)idgumbnovica,NULL,NULL);

            CreateWindowExW(0,L"BUTTON",L"Odpri Namizje",WS_VISIBLE|WS_CHILD,
                300,270,200,50,hwnd,(HMENU)idgumbnamizje,NULL,NULL);
            break;
        }
        case WM_COMMAND:{
            if(LOWORD(wparam)==idgumbnovica) {
                system("start /B python -m http.server 5000");
                Sleep(500);
                ShellExecuteW(NULL,L"open",L"http://127.0.0.1:5000/24ur.html",NULL,NULL,SW_SHOWNORMAL);
            }
            if(LOWORD(wparam)==idgumbnamizje) {
                CreateWindowExW(0,L"DesktopWindowClass",L"Simulacija Namizja",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,
                    800,600,hwnd,NULL,NULL,NULL);
            }
            break;
        }
        case WM_CLOSE: {
            CreateWindowExW(0,L"PasswordWindowClass",L"Vhod v sistem - Geslo",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
                400,300,320,180,hwnd,NULL,GetModuleHandle(NULL),NULL);
            break;
        }
        case WM_DESTROY: {
            PostQuitMessage(0);
            break;
        }
        default:
            return DefWindowProcW(hwnd,umsg,wparam,lparam);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hinstance,HINSTANCE hprevinstance,LPSTR lpcmdline,int ncmdshow){
    Gdiplus::GdiplusStartupInput gsi;
    Gdiplus::GdiplusStartup(&gdiplustoken,&gsi,NULL);

    WNDCLASSW wc={0};
    wc.lpfnWndProc=windowproc;
    wc.hInstance=hinstance;
    wc.lpszClassName=L"ŠiškaOknoClass";
    wc.hCursor=LoadCursor(NULL,IDC_ARROW);
    wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    RegisterClassW(&wc);

    WNDCLASSW wcpass={0};
    wcpass.lpfnWndProc=passwordproc;
    wcpass.hInstance=hinstance;
    wcpass.lpszClassName=L"PasswordWindowClass";
    wcpass.hCursor=LoadCursor(NULL,IDC_ARROW);
    wcpass.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    RegisterClassW(&wcpass);

    WNDCLASSW wcdesktop={0};
    wcdesktop.style=CS_DBLCLKS;
    wcdesktop.lpfnWndProc=desktopproc;
    wcdesktop.hInstance=hinstance;
    wcdesktop.lpszClassName=L"DesktopWindowClass";
    wcdesktop.hCursor=LoadCursor(NULL,IDC_ARROW);
    RegisterClassW(&wcdesktop);

    WNDCLASSW wcdb={0};
    wcdb.lpfnWndProc=databaseproc;
    wcdb.hInstance=hinstance;
    wcdb.lpszClassName=L"DatabaseWindowClass";
    wcdb.hCursor=LoadCursor(NULL,IDC_ARROW);
    wcdb.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    RegisterClassW(&wcdb);
    HWND hwnd=CreateWindowExW(0,L"ŠiškaOknoClass",L"Šiška - Informativni dan",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
        800,600,NULL,NULL,hinstance,NULL);
    ShowWindow(hwnd,ncmdshow);

    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    Gdiplus::GdiplusShutdown(gdiplustoken);
    return 0;
}