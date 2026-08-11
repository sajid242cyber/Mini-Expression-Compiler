/* =====================================================================
   ui.c  -  ONLY the window and the HTML report.  No compiler work
            is done in this file.  It just calls compileSource() and
            shows the three text results that come back.

        PART 1  the example programs
        PART 2  the HTML report writer  (the pretty page for the browser)
        PART 3  the window itself       (buttons, boxes, dark colours)
        PART 4  main()
   ===================================================================== */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "compiler.h"

#define ID_SOURCE   101
#define ID_TREE     102
#define ID_OUTPUT   103
#define ID_COMPILE  201
#define ID_CLEAR    202
#define ID_EX1      203
#define ID_EX2      204
#define ID_EX3      205
#define ID_HTML     206
#define ID_LBL_SRC  301
#define ID_LBL_TREE 302
#define ID_LBL_OUT  303
#define ID_STATUS   304

/* the dark colours of the window */
#define COL_BACK   RGB(0x0b,0x10,0x20)
#define COL_PANEL  RGB(0x11,0x18,0x30)
#define COL_TEXT   RGB(0xd6,0xdd,0xee)
#define COL_BLUE   RGB(0x60,0xa5,0xfa)
#define COL_YELLOW RGB(0xfb,0xbf,0x24)
#define COL_CYAN   RGB(0x22,0xd3,0xee)
#define COL_OK     RGB(0x4a,0xde,0x80)
#define COL_FAIL   RGB(0xf8,0x71,0x71)

static HWND   hSource, hTree, hOutput, hStatus;
static HFONT  hMono, hBold;
static HBRUSH brBack, brPanel;
static int    lastOk = 1;

/* =====================================================================
   PART 1  -  the three example programs
   ===================================================================== */
static const char *example1 =
    "total = (price * quantity) + tax;\r\n"
    "result = (a + b) * 2;\r\n";

static const char *example2 =
    "x = 2 + 3 * 4 - 10 / 5;\r\n"
    "y = (x + 8) * 2;\r\n"
    "z = y % 7;\r\n"
    "big = z > 3;\r\n";

static const char *example3 =
    "total = price @ 2;\r\n"
    "result = (a + b * 2;\r\n"
    "value = 10 / 0;\r\n"
    "sum = later + 1;\r\n"
    "later = 5;\r\n"
    "bad = ;\r\n";

/* =====================================================================
   PART 2  -  the HTML report
   It reads the report text, cuts it at every "========== ... =========="
   line, and turns each piece into a coloured card.
   ===================================================================== */
static char asmWord[18][8] = {
    "LOAD","STORE","ADD","SUB","MUL","DIV","MOD","CMP","NEG","HALT",
    "SETLT","SETGT","SETLE","SETGE","SETEQ","SETNE","ERROR","Line"
};

static int isAsmWord(const char *w) {
    int i;
    for (i = 0; i < 18; i++) if (strcmp(w, asmWord[i]) == 0) return 1;
    return 0;
}

static void putSafe(FILE *f, char c) {
    if      (c == '&') fputs("&amp;", f);
    else if (c == '<') fputs("&lt;", f);
    else if (c == '>') fputs("&gt;", f);
    else               fputc(c, f);
}

/* prints one line, giving numbers, temporaries and keywords a colour */
static void putLine(FILE *f, const char *line) {
    char word[40];
    int i = 0, n;
    while (line[i] != '\0') {
        if (isalnum((unsigned char)line[i]) || line[i] == '_') {
            n = 0;
            while ((isalnum((unsigned char)line[i]) || line[i] == '_') && n < 39)
                word[n++] = line[i++];
            word[n] = '\0';
            if (isdigit((unsigned char)word[0]))              fprintf(f, "<i class=n>%s</i>", word);
            else if (word[0]=='t' && isdigit((unsigned char)word[1])) fprintf(f, "<i class=t>%s</i>", word);
            else if (isAsmWord(word))                         fprintf(f, "<i class=k>%s</i>", word);
            else                                              fprintf(f, "%s", word);
            continue;
        }
        putSafe(f, line[i]);
        i++;
    }
    fputc('\n', f);
}

/* finds the text that comes just after a "========== title ==========" line */
static const char *findSection(const char *title) {
    static char pattern[140];
    const char *p;
    sprintf(pattern, "========== %s ==========", title);
    p = strstr(reportText(), pattern);
    if (p == NULL) return NULL;
    p = strchr(p, '\n');
    if (p != NULL) p++;
    return p;
}

/* prints the lines of one section, stopping at the next "==========" line */
static void putSection(FILE *f, const char *p) {
    char line[600];
    int n;
    if (p == NULL) { fputs("(not run)\n", f); return; }
    while (*p != '\0') {
        n = 0;
        while (*p != '\0' && *p != '\n' && n < 590) line[n++] = *p++;
        line[n] = '\0';
        if (*p == '\n') p++;
        while (n > 0 && (line[n-1] == '\r' || line[n-1] == ' ')) line[--n] = '\0';
        if (strncmp(line, "==========", 10) == 0) return;
        if (line[0] == '\0') fputc('\n', f);
        else putLine(f, line);
    }
}

/* one of the seven columns of the board */
static void column(FILE *f, int number, const char *name, int ok, int last) {
    fprintf(f, "<div class=col><div class='head p%d'><b>%d</b>%s"
               "<span class='tick %s'>%s</span></div><div class=body>",
            number, number, name, ok ? "good" : "bad",
            ok ? "&#10003;" : "&#10007;");
    (void)last;
}

static void columnEnd(FILE *f, const char *left, const char *right, int ok, int last) {
    fprintf(f, "</div><div class=foot><span>%s</span><span class='%s'>%s</span></div></div>",
            left, ok ? "ok" : "bad2", right);
    if (last == 0) fputs("<div class=arrow>&#8250;</div>", f);
}

static int writeHtmlReport(const char *source, const char *fileName) {
    FILE *f;
    char left[60], right[60];
    int  i, ok;

    f = fopen(fileName, "w");
    if (f == NULL) return 0;
    ok = (stats.total == 0);

    /* ---------------- the style ---------------- */
    fputs("<!DOCTYPE html><html><head><meta charset=\"UTF-8\">\n"
          "<title>Mini Expression Compiler - Report</title><style>\n"
          "*{box-sizing:border-box;margin:0;padding:0}\n"
          "body{background:#0b1020;color:#e2e8f0;font-family:'Segoe UI',sans-serif;font-size:13px}\n"
          ".top{background:linear-gradient(135deg,#141a33,#1a2246);padding:13px 20px;\n"
          "border-bottom:1px solid #26304f;display:flex;align-items:center;gap:13px}\n"
          ".mk{width:34px;height:34px;border-radius:9px;background:linear-gradient(135deg,#22d3ee,#6366f1);\n"
          "display:flex;align-items:center;justify-content:center;font-weight:800;color:#0b1020}\n"
          "h1{font-size:15px}.sub{font-size:11px;color:#7c89a8;margin-top:2px}\n"
          ".res{margin-left:auto;padding:8px 16px;border-radius:8px;font-weight:700;font-size:12px}\n"
          ".res.good{background:rgba(34,197,94,.12);border:1px solid rgba(34,197,94,.4);color:#4ade80}\n"
          ".res.bad{background:rgba(239,68,68,.12);border:1px solid rgba(239,68,68,.4);color:#f87171}\n"
          ".res small{font-weight:400;opacity:.75}\n"
          ".srcbar{padding:18px 20px 20px;background:#0e1428;border-bottom:1px solid #1d2745;\n"
          "display:flex;align-items:flex-start;gap:18px}\n"
          ".srcbar .lbl{font-size:10px;font-weight:700;letter-spacing:1px;color:#5b688c;padding-top:7px}\n"
          ".srcbar pre{background:#111830;border:1px solid #232d4d;border-radius:8px;\n"
          "padding:12px 16px;line-height:1.85;font-size:13px;flex:1}\n"
          ".board{display:flex;align-items:stretch;padding:15px 20px 22px;overflow-x:auto}\n"
          ".col{flex:1;min-width:216px;background:#111830;border:1px solid #232d4d;\n"
          "border-radius:10px;display:flex;flex-direction:column;overflow:hidden}\n"
          ".head{padding:8px 11px;font-size:10.5px;font-weight:700;letter-spacing:.6px;\n"
          "text-transform:uppercase;display:flex;align-items:center;gap:7px;border-bottom:1px solid #1d2745}\n"
          ".head b{width:19px;height:19px;border-radius:5px;display:flex;align-items:center;\n"
          "justify-content:center;font-size:10.5px;color:#0b1020;flex-shrink:0}\n"
          ".tick{margin-left:auto;font-size:12px}.tick.good{color:#4ade80}.tick.bad{color:#f87171}\n"
          ".body{padding:10px 12px;font-family:Consolas,monospace;font-size:12.5px;line-height:1.7;\n"
          "color:#cbd5e8;height:450px;overflow:auto;white-space:pre}\n"
          ".foot{padding:7px 11px;border-top:1px solid #1d2745;font-size:11px;color:#93a1bd;\n"
          "background:#0e1428;display:flex;justify-content:space-between;gap:6px}\n"
          ".foot b{color:#e2e8f0}.ok{color:#4ade80}.bad2{color:#f87171}\n"
          ".arrow{display:flex;align-items:center;justify-content:center;width:20px;\n"
          "color:#22c55e;font-size:17px;flex-shrink:0}\n"
          ".p1{background:rgba(96,165,250,.10);color:#60a5fa}.p1 b{background:#60a5fa}\n"
          ".p2{background:rgba(192,132,252,.10);color:#c084fc}.p2 b{background:#c084fc}\n"
          ".p3{background:rgba(251,191,36,.10);color:#fbbf24}.p3 b{background:#fbbf24}\n"
          ".p4{background:rgba(244,114,182,.10);color:#f472b6}.p4 b{background:#f472b6}\n"
          ".p5{background:rgba(34,211,238,.10);color:#22d3ee}.p5 b{background:#22d3ee}\n"
          ".p6{background:rgba(74,222,128,.10);color:#4ade80}.p6 b{background:#4ade80}\n"
          ".p7{background:rgba(251,146,60,.10);color:#fb923c}.p7 b{background:#fb923c}\n"
          "pre{font-family:Consolas,monospace;font-size:12px;color:#c7d2e8}\n"
          "i{font-style:normal}.n{color:#fb923c}.k{color:#c084fc}.t{color:#22d3ee}\n"
          ".errbox{margin:0 20px 24px;background:#1a1220;border:1px solid #6b2340;\n"
          "border-radius:10px;overflow:hidden}\n"
          ".errbox .eh{padding:10px 15px;background:rgba(239,68,68,.12);color:#f87171;\n"
          "font-weight:700;font-size:11.5px;letter-spacing:.7px}\n"
          ".errbox .eb{padding:12px 15px;font-family:Consolas,monospace;font-size:12px;\n"
          "white-space:pre;color:#e8b7b7}\n"
          ".dim{color:#93a1bd}\n"
          "@media print{body{background:#fff;color:#111}.body{height:auto}}\n"
          "</style></head><body>\n", f);

    /* ---------------- title bar ---------------- */
    fputs("<div class=top><div class=mk>C</div><div><h1>Mini Expression Compiler</h1>"
          "<div class=sub>Compiler Design Lab Project &middot; 7 Phases side by side"
          "</div></div>", f);
    if (ok) fputs("<div class='res good'>&#10003; COMPILATION SUCCESSFUL"
                  " <small>0 errors</small></div>", f);
    else fprintf(f, "<div class='res bad'>&#10007; COMPILATION FAILED"
                    " <small>%d error(s)</small></div>", stats.total);
    fputs("</div>\n", f);

    /* ---------------- the source line ---------------- */
    fputs("<div class=srcbar><span class=lbl>SOURCE</span><pre>", f);
    for (i = 0; source[i] != '\0'; i++)
        if (source[i] != '\r') putSafe(f, source[i]);
    fputs("</pre></div>\n<div class=board>\n", f);

    /* ---------------- column 1 : lexical ---------------- */
    column(f, 1, "Lexical", stats.lexErr == 0, 0);
    putSection(f, findSection("PHASE 1 : LEXICAL ANALYSIS"));
    sprintf(left, "tokens <b>%d</b>", stats.tokens);
    sprintf(right, "%d errors", stats.lexErr);
    columnEnd(f, left, right, stats.lexErr == 0, 0);

    /* ---------------- column 2 : syntax ---------------- */
    column(f, 2, "Syntax", stats.synErr == 0, 0);
    putSection(f, findSection("PHASE 2 : SYNTAX ANALYSIS"));
    fputs("\n<i class=dim>grammar rules used:\n\n"
          "statement\n  -&gt; ID = expr ;\n\nexpr\n  -&gt; additive\n\n"
          "additive\n  -&gt; term\n     { (+|-) term }\n\n"
          "term\n  -&gt; unary\n     { (*|/|%) unary }\n\n"
          "unary\n  -&gt; - unary\n  -&gt; primary\n\n"
          "primary\n  -&gt; NUMBER\n  -&gt; IDENTIFIER\n  -&gt; ( expr )</i>\n", f);
    sprintf(right, "%s", stats.synErr == 0 ? "valid" : "failed");
    columnEnd(f, "checked", right, stats.synErr == 0, 0);

    /* ---------------- column 3 : parse tree ---------------- */
    column(f, 3, "Parse Tree", stats.synErr == 0, 0);
    putSection(f, findSection("PARSE TREE"));
    fputs("\n<i class=dim>* and / sit deeper in\nthe tree, so they are\nworked out first</i>\n", f);
    sprintf(left, "nodes <b>%d</b>", stats.nodes);
    columnEnd(f, left, "built", stats.synErr == 0, 0);

    /* ---------------- column 4 : semantic ---------------- */
    column(f, 4, "Semantic", stats.semErr == 0, 0);
    putSection(f, findSection("PHASE 3 : SEMANTIC ANALYSIS"));
    fputs("\n<i class=dim>checked:\n - a variable used\n   before it gets\n   a value\n"
          " - division by zero</i>\n", f);
    sprintf(left, "variables <b>%d</b>", stats.symbols);
    sprintf(right, "%d errors", stats.semErr);
    columnEnd(f, left, right, stats.semErr == 0, 0);

    /* ---------------- column 5 : three address code ---------------- */
    column(f, 5, "3-Address", ok, 0);
    if (ok) {
        putSection(f, findSection("PHASE 4 : INTERMEDIATE CODE (THREE ADDRESS CODE)"));
        fputs("\n<i class=dim>one operator per line\n\nt1 t2 t3 ... hold the\npart answers</i>\n", f);
        sprintf(left, "instructions <b>%d</b>", stats.before);
        columnEnd(f, left, "built", 1, 0);
    } else {
        fputs("<i class=dim>skipped\n\nerrors were found in\nthe earlier phases,\n"
              "so no code is built</i>\n", f);
        columnEnd(f, "&mdash;", "skipped", 0, 0);
    }

    /* ---------------- column 6 : optimization ---------------- */
    column(f, 6, "Optimize", ok, 0);
    if (ok) {
        putSection(f, findSection("PHASE 5 : OPTIMIZED CODE"));
        fputs("\n<i class=dim>1 constant folding\n2 constant propagation\n"
              "3 dead temporary\n  removal</i>\n", f);
        sprintf(left, "<b>%d</b> &#8594; <b>%d</b>", stats.before, stats.after);
        sprintf(right, "removed %d", stats.before - stats.after);
        columnEnd(f, left, right, 1, 0);
    } else {
        fputs("<i class=dim>skipped</i>\n", f);
        columnEnd(f, "&mdash;", "skipped", 0, 0);
    }

    /* ---------------- column 7 : target code ---------------- */
    column(f, 7, "Target", ok, 1);
    if (ok) {
        putSection(f, findSection("PHASE 6 : TARGET CODE (EDUCATIONAL ASSEMBLY)"));
        fputs("\n<i class=dim>LOAD  = bring in\nSTORE = put back\nHALT  = the end</i>\n", f);
        sprintf(left, "instructions <b>%d</b>", stats.target);
        columnEnd(f, left, "done", 1, 1);
    } else {
        fputs("<i class=dim>skipped</i>\n", f);
        columnEnd(f, "&mdash;", "skipped", 0, 1);
    }

    fputs("\n</div>\n", f);

    /* ---------------- the error list, only when something is wrong ------- */
    if (ok == 0) {
        fprintf(f, "<div class=errbox><div class=eh>ERROR LIST &nbsp;&mdash;&nbsp; %d found"
                   "</div><div class=eb>", stats.total);
        putSection(f, findSection("ERROR LIST"));
        fputs("</div></div>\n", f);
    }

    fputs("</body></html>\n", f);
    fclose(f);
    return 1;
}

/* =====================================================================
   PART 3  -  the window
   ===================================================================== */
static void setText(HWND h, const char *t) { SetWindowTextA(h, t); }

static void doCompile(void) {
    static char src[MAX_SRC];
    GetWindowTextA(hSource, src, MAX_SRC - 1);
    if (src[0] == '\0') {
        setText(hOutput, "Write an expression on the left, then press Compile.");
        setText(hTree, "");
        setText(hStatus, "Nothing to compile");
        return;
    }
    compileSource(src);
    lastOk = (stats.total == 0);
    setText(hOutput, reportText());
    setText(hTree, parseTreeText());
    setText(hStatus, statusText());
    InvalidateRect(hStatus, NULL, TRUE);
}

static void doHtmlReport(void) {
    static char src[MAX_SRC];
    GetWindowTextA(hSource, src, MAX_SRC - 1);
    if (src[0] == '\0') { setText(hStatus, "Write something first"); return; }

    doCompile();
    if (writeHtmlReport(src, "report.html") == 1) {
        setText(hStatus, "report.html saved - opening it in the browser");
        ShellExecuteA(NULL, "open", "report.html", NULL, NULL, SW_SHOWNORMAL);
    } else {
        setText(hStatus, "Could not write report.html");
    }
}

static HWND makeLabel(HWND parent, const char *text, int id) {
    HWND h = CreateWindowA("STATIC", text, WS_CHILD | WS_VISIBLE,
                           0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(h, WM_SETFONT, (WPARAM)hBold, TRUE);
    return h;
}

static HWND makeEdit(HWND parent, int id, int readOnly) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN;
    HWND h;
    if (readOnly == 1) style |= ES_READONLY;
    h = CreateWindowA("EDIT", "", style, 0, 0, 10, 10,
                      parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(h, WM_SETFONT, (WPARAM)hMono, TRUE);
    SendMessageA(h, EM_SETLIMITTEXT, (WPARAM)(MAX_OUT - 1), 0);
    return h;
}

static void makeButton(HWND parent, const char *text, int id) {
    HWND h = CreateWindowA("BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                           0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(h, WM_SETFONT, (WPARAM)hBold, TRUE);
}

/* puts every box in its place; called again whenever the window is resized */
static void layout(HWND hwnd) {
    RECT rc;
    int w, h, gap = 8, labelH = 18, barH = 34, topH, leftW, y;

    GetClientRect(hwnd, &rc);
    w = rc.right;
    h = rc.bottom;
    topH = (h - barH - gap * 4 - labelH * 2) * 42 / 100;
    if (topH < 110) topH = 110;
    leftW = (w - gap * 3) * 52 / 100;

    MoveWindow(GetDlgItem(hwnd, ID_LBL_SRC), gap, gap, leftW, labelH, TRUE);
    MoveWindow(hSource, gap, gap + labelH, leftW, topH, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_LBL_TREE), gap*2 + leftW, gap, w - leftW - gap*3, labelH, TRUE);
    MoveWindow(hTree, gap*2 + leftW, gap + labelH, w - leftW - gap*3, topH, TRUE);

    y = gap*2 + labelH + topH;
    MoveWindow(GetDlgItem(hwnd, ID_COMPILE), gap,       y, 110, 26, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_CLEAR),   gap + 118, y,  75, 26, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_EX1),     gap + 201, y,  95, 26, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_EX2),     gap + 304, y,  95, 26, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_EX3),     gap + 407, y, 125, 26, TRUE);
    MoveWindow(GetDlgItem(hwnd, ID_HTML),    gap + 540, y, 125, 26, TRUE);
    MoveWindow(hStatus,                      gap + 675, y + 5, w - gap - 683, 20, TRUE);

    MoveWindow(GetDlgItem(hwnd, ID_LBL_OUT), gap, y + barH, w - gap*2, labelH, TRUE);
    MoveWindow(hOutput, gap, y + barH + labelH, w - gap*2,
               h - (y + barH + labelH) - gap, TRUE);
}

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {

    case WM_CREATE:
        brBack  = CreateSolidBrush(COL_BACK);
        brPanel = CreateSolidBrush(COL_PANEL);
        hMono = CreateFontA(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                            FIXED_PITCH | FF_MODERN, "Consolas");
        hBold = CreateFontA(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                            DEFAULT_PITCH | FF_SWISS, "Segoe UI");

        makeLabel(hwnd, "EXPRESSION  -  write one assignment per line", ID_LBL_SRC);
        makeLabel(hwnd, "PARSE TREE", ID_LBL_TREE);
        makeLabel(hwnd, "COMPILER OUTPUT  -  all phases", ID_LBL_OUT);

        hSource = makeEdit(hwnd, ID_SOURCE, 0);
        hTree   = makeEdit(hwnd, ID_TREE, 1);
        hOutput = makeEdit(hwnd, ID_OUTPUT, 1);

        makeButton(hwnd, "Compile  (F5)", ID_COMPILE);
        makeButton(hwnd, "Clear", ID_CLEAR);
        makeButton(hwnd, "Example 1", ID_EX1);
        makeButton(hwnd, "Example 2", ID_EX2);
        makeButton(hwnd, "Example 3 (errors)", ID_EX3);
        makeButton(hwnd, "HTML Report", ID_HTML);

        hStatus = CreateWindowA("STATIC", "Ready", WS_CHILD | WS_VISIBLE,
                                0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)ID_STATUS, NULL, NULL);
        SendMessageA(hStatus, WM_SETFONT, (WPARAM)hBold, TRUE);

        setText(hSource, example1);
        return 0;

    case WM_SIZE:
        layout(hwnd);
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_COMPILE: doCompile(); return 0;
        case ID_HTML:    doHtmlReport(); return 0;
        case ID_CLEAR:
            setText(hSource, ""); setText(hTree, ""); setText(hOutput, "");
            setText(hStatus, "Cleared");
            SetFocus(hSource);
            return 0;
        case ID_EX1: setText(hSource, example1); setText(hStatus, "Example 1 loaded"); return 0;
        case ID_EX2: setText(hSource, example2); setText(hStatus, "Example 2 loaded"); return 0;
        case ID_EX3: setText(hSource, example3); setText(hStatus, "Example 3 loaded"); return 0;
        }
        return 0;

    /* these two messages give the boxes and labels their dark colours */
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, COL_TEXT);
        SetBkColor((HDC)wp, COL_PANEL);
        return (LRESULT)brPanel;

    case WM_CTLCOLORSTATIC: {
        int id = GetDlgCtrlID((HWND)lp);
        SetBkColor((HDC)wp, COL_BACK);
        if      (id == ID_LBL_SRC)  SetTextColor((HDC)wp, COL_BLUE);
        else if (id == ID_LBL_TREE) SetTextColor((HDC)wp, COL_YELLOW);
        else if (id == ID_LBL_OUT)  SetTextColor((HDC)wp, COL_CYAN);
        else if (id == ID_STATUS)   SetTextColor((HDC)wp, lastOk ? COL_OK : COL_FAIL);
        else                        SetTextColor((HDC)wp, COL_TEXT);
        return (LRESULT)brBack;
    }

    case WM_DESTROY:
        DeleteObject(hMono);  DeleteObject(hBold);
        DeleteObject(brBack); DeleteObject(brPanel);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

/* =====================================================================
   PART 4  -  main : opens the window and waits for the buttons
   ===================================================================== */
int main(void) {
    WNDCLASSA wc;
    HWND hwnd;
    MSG msg;
    HACCEL accel;
    ACCEL keys[1];

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc   = windowProc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(COL_BACK);
    wc.lpszClassName = "MiniExprCompiler";
    RegisterClassA(&wc);

    hwnd = CreateWindowA("MiniExprCompiler",
                         "Mini Expression Compiler  -  Compiler Design Lab Project",
                         WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1150, 740,
                         NULL, NULL, wc.hInstance, NULL);
    if (hwnd == NULL) return 1;

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    keys[0].fVirt = FVIRTKEY;                    /* F5 also compiles */
    keys[0].key   = VK_F5;
    keys[0].cmd   = ID_COMPILE;
    accel = CreateAcceleratorTableA(keys, 1);

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (TranslateAcceleratorA(hwnd, accel, &msg) == 0) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    DestroyAcceleratorTable(accel);
    return 0;
}
