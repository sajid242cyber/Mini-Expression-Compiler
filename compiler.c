/* =====================================================================
   compiler.c  -  THE WHOLE COMPILER.  No window code is in this file.

   The language it accepts is only assignment expressions:

        total  = (price * quantity) + tax;
        result = (a + b) * 2;
        x      = 2 + 3 * 4 - 10 / 5;

   The seven phases are in this order down the file:

        PART 1  helpers      output text + the error list
        PART 2  PHASE 1      Lexical Analysis   (characters -> tokens)
        PART 3  PARSE TREE   the tree structure itself
        PART 4  PHASE 2      Syntax Analysis    (tokens -> tree)
        PART 5  PHASE 3      Semantic Analysis  (symbol table + meaning)
        PART 6  PHASE 4      Intermediate Code  (three address code)
        PART 7  PHASE 5      Optimization       (make the code smaller)
        PART 8  PHASE 6      Target Code        (assembly like output)
        PART 9  PHASE 7      Error Reporting + the driver
   ===================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include "compiler.h"

struct Stats stats;

/* =====================================================================
   PART 1  -  HELPERS : the report text and the error list
   ===================================================================== */
static char outBuf[MAX_OUT];
static int  outLen = 0;

static void outClear(void) { outLen = 0; outBuf[0] = '\0'; }

/* works like printf, but writes into outBuf instead of the screen */
static void outPrint(const char *fmt, ...) {
    char line[900];
    va_list ap;
    int n;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    n = (int)strlen(line);
    if (outLen + n >= MAX_OUT - 1) return;
    strcpy(outBuf + outLen, line);
    outLen += n;
}

/* One error = which phase found it, which line, and what is wrong.
   They are collected in a list so many errors can be shown at once
   instead of stopping at the first one.                            */
struct Error {
    char phase[12];
    int  line;
    char message[160];
};
static struct Error errorList[MAX_ERRORS];
static int errorTotal = 0;

static void addError(const char *phase, int line, const char *fmt, ...) {
    va_list ap;
    if (errorTotal >= MAX_ERRORS) return;
    strncpy(errorList[errorTotal].phase, phase, 11);
    errorList[errorTotal].phase[11] = '\0';
    errorList[errorTotal].line = line;
    va_start(ap, fmt);
    vsnprintf(errorList[errorTotal].message, 160, fmt, ap);
    va_end(ap);
    errorTotal++;
}

static int errCountOf(const char *phase) {
    int i, n = 0;
    for (i = 0; i < errorTotal; i++)
        if (strcmp(errorList[i].phase, phase) == 0) n++;
    return n;
}

/* =====================================================================
   PART 2  -  PHASE 1 : LEXICAL ANALYSIS
   Reads the program one character at a time and cuts it into tokens.
   ===================================================================== */
struct Token {
    char type[12];         /* IDENTIFIER  NUMBER  OPERATOR  SEPARATOR  EOF */
    char text[NAME_LEN];   /* the characters exactly as written           */
    int  line;
};
static struct Token tok[MAX_TOKENS];
static int tokCount = 0;

/* operators that are made of two characters must be tested first,
   otherwise "==" would be read as two separate "=" tokens         */
static char twoChar[6][3] = { "==", "!=", "<=", ">=", "&&", "||" };

static void addToken(const char *type, const char *text, int line) {
    if (tokCount >= MAX_TOKENS) return;
    strncpy(tok[tokCount].type, type, 11);  tok[tokCount].type[11] = '\0';
    strncpy(tok[tokCount].text, text, NAME_LEN - 1);
    tok[tokCount].text[NAME_LEN - 1] = '\0';
    tok[tokCount].line = line;
    tokCount++;
}

static void runLexer(const char *s) {
    int i = 0, line = 1, n, j, found;
    char w[NAME_LEN];

    tokCount = 0;

    while (s[i] != '\0') {

        if (s[i] == '\n') { line++; i++; continue; }        /* new line   */
        if (isspace((unsigned char)s[i])) { i++; continue; } /* space, tab */

        if (s[i] == '/' && s[i+1] == '/') {                 /* // comment */
            while (s[i] != '\0' && s[i] != '\n') i++;
            continue;
        }

        /* ---- a name : letter, then letters or digits ---- */
        if (isalpha((unsigned char)s[i]) || s[i] == '_') {
            n = 0;
            while (isalnum((unsigned char)s[i]) || s[i] == '_') {
                if (n < NAME_LEN - 1) w[n++] = s[i];
                i++;
            }
            w[n] = '\0';
            addToken("IDENTIFIER", w, line);
            continue;
        }

        /* ---- a number : digits only ---- */
        if (isdigit((unsigned char)s[i])) {
            n = 0;
            while (isdigit((unsigned char)s[i])) {
                if (n < NAME_LEN - 1) w[n++] = s[i];
                i++;
            }
            if (isalpha((unsigned char)s[i]) || s[i] == '_') {   /* like 12abc */
                while (isalnum((unsigned char)s[i]) || s[i] == '_') {
                    if (n < NAME_LEN - 1) w[n++] = s[i];
                    i++;
                }
                w[n] = '\0';
                addError("LEXICAL", line, "'%s' is not a valid number.", w);
                continue;
            }
            w[n] = '\0';
            addToken("NUMBER", w, line);
            continue;
        }

        /* ---- an operator made of two characters ---- */
        found = 0;
        for (j = 0; j < 6; j++) {
            if (s[i] == twoChar[j][0] && s[i+1] == twoChar[j][1]) {
                addToken("OPERATOR", twoChar[j], line);
                i += 2;
                found = 1;
                break;
            }
        }
        if (found == 1) continue;

        /* ---- an operator made of one character ---- */
        if (strchr("+-*/%=<>", s[i]) != NULL) {
            w[0] = s[i]; w[1] = '\0';
            addToken("OPERATOR", w, line);
            i++;
            continue;
        }

        /* ---- a bracket or a semicolon ---- */
        if (strchr("();", s[i]) != NULL) {
            w[0] = s[i]; w[1] = '\0';
            addToken("SEPARATOR", w, line);
            i++;
            continue;
        }

        /* ---- anything else does not belong to the language ---- */
        addError("LEXICAL", line, "Invalid character '%c' in the program.", s[i]);
        i++;
    }
    addToken("EOF", "end of file", line);
}

static void showTokens(void) {
    int i;
    outPrint("%-6s %-13s %s\r\n", "LINE", "TYPE", "TOKEN");
    outPrint("-----------------------------------------------------------\r\n");
    for (i = 0; i < tokCount; i++)
        outPrint("%-6d %-13s %s\r\n", tok[i].line, tok[i].type, tok[i].text);
    outPrint("-----------------------------------------------------------\r\n");
    outPrint("Total tokens: %d\r\n", tokCount);
}

/* =====================================================================
   PART 3  -  THE PARSE TREE
   The tree is only an array.  A child is kept as the index number of
   another node, so no pointers are needed anywhere.
   ===================================================================== */
/* An operator node has 2 children, but the PROGRAM node has one child
   for every line of the program, so the list has to be bigger than 2. */
#define MAX_KIDS 60

struct Node {
    char label[NAME_LEN];    /* "ASSIGNMENT", "+", "price", "10" ... */
    int  kid[MAX_KIDS];
    int  kidCount;
    int  line;
};
static struct Node tree[MAX_NODES];
static int nodeCount = 0;
static int currentLine = 1;

static int newNode(const char *label) {
    if (nodeCount >= MAX_NODES) return 0;
    strncpy(tree[nodeCount].label, label, NAME_LEN - 1);
    tree[nodeCount].label[NAME_LEN - 1] = '\0';
    tree[nodeCount].kidCount = 0;
    tree[nodeCount].line = currentLine;
    nodeCount++;
    return nodeCount - 1;
}

static void addKid(int parent, int kid) {
    if (tree[parent].kidCount >= MAX_KIDS) return;
    tree[parent].kid[ tree[parent].kidCount ] = kid;
    tree[parent].kidCount++;
}

/* draws one node, then its children one level further in */
static void drawTree(int n, const char *prefix, int isLast, int isRoot) {
    char childPrefix[200];
    int i;

    if (isRoot == 1) {
        outPrint("%s\r\n", tree[n].label);
        strcpy(childPrefix, "");
    } else {
        outPrint("%s%s%s\r\n", prefix, isLast ? "\\-- " : "+-- ", tree[n].label);
        strncpy(childPrefix, prefix, 190);
        childPrefix[190] = '\0';
        strcat(childPrefix, isLast ? "    " : "|   ");
    }
    for (i = 0; i < tree[n].kidCount; i++)
        drawTree(tree[n].kid[i], childPrefix, i == tree[n].kidCount - 1, 0);
}

/* =====================================================================
   PART 4  -  PHASE 2 : SYNTAX ANALYSIS  (recursive descent)

   GRAMMAR
     program    -> statement*
     statement  -> IDENTIFIER '=' expression ';'
     expression -> compare
     compare    -> additive [ ('==' '!=' '<' '>' '<=' '>=') additive ]
     additive   -> term { ('+' | '-') term }
     term       -> unary { ('*' | '/' | '%') unary }
     unary      -> '-' unary | primary
     primary    -> NUMBER | IDENTIFIER | '(' expression ')'

   Because "term" sits below "additive", * and / always end up deeper
   in the tree than + and - .  That is where operator precedence comes
   from - no extra code is needed for it.
   ===================================================================== */
static int p = 0;                    /* which token we are looking at */

static int  isType(const char *t) { return strcmp(tok[p].type, t) == 0; }
static int  isText(const char *t) { return strcmp(tok[p].text, t) == 0; }
static int  atEnd(void)           { return strcmp(tok[p].type, "EOF") == 0; }
static int  curLine(void)         { return tok[p].line; }
static void advance(void)         { if (atEnd() == 0) p++; currentLine = tok[p].line; }

static int parseExpression(void);

/* take the token we expect; if it is missing, write down the error */
static void expect(const char *t, const char *what) {
    if (isText(t)) { advance(); return; }
    addError("SYNTAX", curLine(), "Expected %s but found '%s'.", what, tok[p].text);
}

/* after an error, jump to the next ';' and carry on from there */
static void recover(void) {
    while (atEnd() == 0 && isText(";") == 0) advance();
    if (isText(";")) advance();
}

static int parsePrimary(void) {
    int n;
    if (isType("NUMBER") || isType("IDENTIFIER")) {
        n = newNode(tok[p].text);
        advance();
        return n;
    }
    if (isText("(")) {
        advance();
        n = parseExpression();
        expect(")", "')' to close the bracket");
        return n;
    }
    addError("SYNTAX", curLine(), "Expected a number, a variable or '(' but found '%s'.",
             tok[p].text);
    n = newNode("?");
    if (atEnd() == 0) advance();
    return n;
}

static int parseUnary(void) {
    int n;
    if (isText("-")) {                       /* -x  is a minus with one child */
        n = newNode("negative");
        advance();
        addKid(n, parseUnary());
        return n;
    }
    return parsePrimary();
}

static int parseTerm(void) {                 /* * / % are joined first */
    int left = parseUnary(), op;
    while (isText("*") || isText("/") || isText("%")) {
        op = newNode(tok[p].text);
        advance();
        addKid(op, left);
        addKid(op, parseUnary());
        left = op;
    }
    return left;
}

static int parseAdditive(void) {             /* then + and - */
    int left = parseTerm(), op;
    while (isText("+") || isText("-")) {
        op = newNode(tok[p].text);
        advance();
        addKid(op, left);
        addKid(op, parseTerm());
        left = op;
    }
    return left;
}

static int parseExpression(void) {           /* last of all, a comparison */
    int left = parseAdditive(), op;
    if (isText("==") || isText("!=") || isText("<") ||
        isText(">")  || isText("<=") || isText(">=")) {
        op = newNode(tok[p].text);
        advance();
        addKid(op, left);
        addKid(op, parseAdditive());
        return op;
    }
    return left;
}

/* statement -> IDENTIFIER '=' expression ';' */
static int parseStatement(void) {
    int n, line = curLine();

    if (isType("IDENTIFIER") == 0) {
        addError("SYNTAX", line, "A line must start with a variable name, but '%s' was found.",
                 tok[p].text);
        recover();
        return newNode("ERROR");
    }
    n = newNode("ASSIGNMENT");
    tree[n].line = line;
    addKid(n, newNode(tok[p].text));
    advance();

    if (isText("=") == 0) {
        addError("SYNTAX", curLine(), "Expected '=' after '%s' but found '%s'.",
                 tree[ tree[n].kid[0] ].label, tok[p].text);
        recover();
        return n;
    }
    advance();
    addKid(n, parseExpression());
    expect(";", "';' at the end of the line");
    return n;
}

static int runParser(void) {
    int root, before;
    nodeCount = 0;
    p = 0;
    currentLine = tok[0].line;
    root = newNode("PROGRAM");
    while (atEnd() == 0) {
        before = p;
        addKid(root, parseStatement());
        if (p == before) advance();          /* make sure we never get stuck */
    }
    return root;
}

/* =====================================================================
   PART 5  -  PHASE 3 : SEMANTIC ANALYSIS

   The grammar can be perfect while the meaning is still wrong.
   This phase builds the symbol table and looks for two mistakes:

     1. a variable is read on one line but only gets its value later
     2. a division or a remainder by zero
   ===================================================================== */
#define KIND_INPUT    0        /* never given a value here - an input   */
#define KIND_COMPUTED 1        /* this program gives it a value         */

struct Symbol {
    char name[NAME_LEN];
    int  kind;
    int  line;                 /* where it first appears */
    int  uses;                 /* how many times it is read */
};
static struct Symbol symbol[MAX_SYMBOLS];
static int symbolCount = 0;

/* where each variable gets its value, filled in before the real check */
static char assignName[MAX_SYMBOLS][NAME_LEN];
static int  assignLine[MAX_SYMBOLS];
static int  assignCount = 0;

static int findSymbol(const char *name) {
    int i;
    for (i = 0; i < symbolCount; i++)
        if (strcmp(symbol[i].name, name) == 0) return i;
    return -1;
}

static int addSymbol(const char *name, int kind, int line) {
    if (symbolCount >= MAX_SYMBOLS) return -1;
    strncpy(symbol[symbolCount].name, name, NAME_LEN - 1);
    symbol[symbolCount].name[NAME_LEN - 1] = '\0';
    symbol[symbolCount].kind = kind;
    symbol[symbolCount].line = line;
    symbol[symbolCount].uses = 0;
    symbolCount++;
    return symbolCount - 1;
}

static int isNumberText(const char *s) { return isdigit((unsigned char)s[0]); }

/* checks one expression : every variable read, and every division */
static void checkExpression(int n, int line) {
    const char *label = tree[n].label;
    int i, s, j;

    if (tree[n].kidCount == 0) {
        if (isNumberText(label) || strcmp(label, "?") == 0) return;

        s = findSymbol(label);
        if (s >= 0) { symbol[s].uses++; return; }

        /* not known yet - is it given a value further down the program? */
        for (j = 0; j < assignCount; j++) {
            if (strcmp(assignName[j], label) == 0 && assignLine[j] > line) {
                addError("SEMANTIC", line,
                         "Variable '%s' is used here but only gets a value on line %d.",
                         label, assignLine[j]);
                s = addSymbol(label, KIND_COMPUTED, line);
                if (s >= 0) symbol[s].uses++;
                return;
            }
        }
        s = addSymbol(label, KIND_INPUT, line);   /* an input of the program */
        if (s >= 0) symbol[s].uses++;
        return;
    }

    /* dividing by zero can never work */
    if ((strcmp(label, "/") == 0 || strcmp(label, "%") == 0) && tree[n].kidCount == 2) {
        int right = tree[n].kid[1];
        if (tree[right].kidCount == 0 && strcmp(tree[right].label, "0") == 0)
            addError("SEMANTIC", line, "Division by zero is not allowed.");
    }

    for (i = 0; i < tree[n].kidCount; i++) checkExpression(tree[n].kid[i], line);
}

static void runSemantic(int root) {
    int i, k, s, line;

    symbolCount = 0;
    assignCount = 0;

    /* first walk : write down where every variable gets its value */
    for (i = 0; i < tree[root].kidCount; i++) {
        k = tree[root].kid[i];
        if (strcmp(tree[k].label, "ASSIGNMENT") != 0 || tree[k].kidCount < 1) continue;
        if (assignCount < MAX_SYMBOLS) {
            strncpy(assignName[assignCount], tree[ tree[k].kid[0] ].label, NAME_LEN - 1);
            assignName[assignCount][NAME_LEN - 1] = '\0';
            assignLine[assignCount] = tree[k].line;
            assignCount++;
        }
    }

    /* second walk : check the lines in the order they are written */
    for (i = 0; i < tree[root].kidCount; i++) {
        k = tree[root].kid[i];
        if (strcmp(tree[k].label, "ASSIGNMENT") != 0 || tree[k].kidCount < 2) continue;
        line = tree[k].line;

        checkExpression(tree[k].kid[1], line);        /* right side first */

        s = findSymbol(tree[ tree[k].kid[0] ].label); /* then the left side */
        if (s < 0) addSymbol(tree[ tree[k].kid[0] ].label, KIND_COMPUTED, line);
        else       symbol[s].kind = KIND_COMPUTED;
    }
}

static void showSymbolTable(void) {
    int i;
    outPrint("%-16s %-12s %-8s %s\r\n", "NAME", "KIND", "LINE", "TIMES USED");
    outPrint("-----------------------------------------------------------\r\n");
    for (i = 0; i < symbolCount; i++)
        outPrint("%-16s %-12s %-8d %d\r\n", symbol[i].name,
                 symbol[i].kind == KIND_INPUT ? "input" : "computed",
                 symbol[i].line, symbol[i].uses);
    outPrint("-----------------------------------------------------------\r\n");
    outPrint("Variables found: %d\r\n", symbolCount);
    outPrint("(\"input\" means the program never gives it a value, so it comes from outside)\r\n");
}

/* =====================================================================
   PART 6  -  PHASE 4 : INTERMEDIATE CODE  (three address code)

   Every instruction holds at most one operator:   result = arg1 op arg2
   Results that have no name of their own are put into t1, t2, t3 ...
   ===================================================================== */
struct Quad {
    char op[6];
    char arg1[NAME_LEN];
    char arg2[NAME_LEN];
    char result[NAME_LEN];
};
static struct Quad code[MAX_CODE];
static int codeCount = 0;
static int tempCount = 0;

static void emit(const char *op, const char *a1, const char *a2, const char *res) {
    if (codeCount >= MAX_CODE) return;
    strncpy(code[codeCount].op, op, 5);            code[codeCount].op[5] = '\0';
    strncpy(code[codeCount].arg1, a1, NAME_LEN-1); code[codeCount].arg1[NAME_LEN-1] = '\0';
    strncpy(code[codeCount].arg2, a2, NAME_LEN-1); code[codeCount].arg2[NAME_LEN-1] = '\0';
    strncpy(code[codeCount].result, res, NAME_LEN-1); code[codeCount].result[NAME_LEN-1] = '\0';
    codeCount++;
}

/* builds the code for one expression and puts the name that holds
   the answer into "place"                                          */
static void genExpression(int n, char place[]) {
    char left[NAME_LEN], right[NAME_LEN];

    if (tree[n].kidCount == 0) {                    /* a number or a name */
        strncpy(place, tree[n].label, NAME_LEN - 1);
        place[NAME_LEN - 1] = '\0';
        return;
    }
    if (strcmp(tree[n].label, "negative") == 0) {
        genExpression(tree[n].kid[0], left);
        tempCount++;
        sprintf(place, "t%d", tempCount);
        emit("NEG", left, "", place);
        return;
    }
    genExpression(tree[n].kid[0], left);            /* left side first  */
    genExpression(tree[n].kid[1], right);           /* then right side  */
    tempCount++;
    sprintf(place, "t%d", tempCount);               /* a new temporary  */
    emit(tree[n].label, left, right, place);
}

static void runIntermediate(int root) {
    char place[NAME_LEN];
    int i, k;

    codeCount = 0;
    tempCount = 0;

    for (i = 0; i < tree[root].kidCount; i++) {
        k = tree[root].kid[i];
        if (strcmp(tree[k].label, "ASSIGNMENT") != 0 || tree[k].kidCount < 2) continue;
        genExpression(tree[k].kid[1], place);
        emit("=", place, "", tree[ tree[k].kid[0] ].label);
    }
}

static void showCode(void) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if      (strcmp(code[i].op, "=")   == 0) outPrint("    %s = %s\r\n", code[i].result, code[i].arg1);
        else if (strcmp(code[i].op, "NEG") == 0) outPrint("    %s = - %s\r\n", code[i].result, code[i].arg1);
        else outPrint("    %s = %s %s %s\r\n", code[i].result, code[i].arg1,
                      code[i].op, code[i].arg2);
    }
    outPrint("-----------------------------------------------------------\r\n");
    outPrint("Instructions: %d\r\n", codeCount);
}

/* =====================================================================
   PART 7  -  PHASE 5 : OPTIMIZATION

     1. constant folding      3 * 4   is worked out now and becomes 12
     2. constant propagation  t1 is 12, so  2 + t1  becomes  2 + 12
     3. dead temporary removal  a t1 nobody reads is deleted
   ===================================================================== */
static int isNumber(const char *s) {
    int i = 0;
    if (s[0] == '-') i = 1;
    if (s[i] == '\0') return 0;
    while (s[i] != '\0') {
        if (isdigit((unsigned char)s[i]) == 0) return 0;
        i++;
    }
    return 1;
}

static int isTemp(const char *s) {
    int i;
    if (s[0] != 't' || s[1] == '\0') return 0;
    for (i = 1; s[i] != '\0'; i++)
        if (isdigit((unsigned char)s[i]) == 0) return 0;
    return 1;
}

/* 1. work the answer out now instead of at run time */
static int fold(struct Quad *q) {
    int x, y, answer;
    if (isNumber(q->arg1) == 0 || isNumber(q->arg2) == 0) return 0;
    x = atoi(q->arg1);
    y = atoi(q->arg2);

    if      (strcmp(q->op, "+")  == 0) answer = x + y;
    else if (strcmp(q->op, "-")  == 0) answer = x - y;
    else if (strcmp(q->op, "*")  == 0) answer = x * y;
    else if (strcmp(q->op, "/")  == 0) { if (y == 0) return 0; answer = x / y; }
    else if (strcmp(q->op, "%")  == 0) { if (y == 0) return 0; answer = x % y; }
    else if (strcmp(q->op, "<")  == 0) answer = (x <  y);
    else if (strcmp(q->op, ">")  == 0) answer = (x >  y);
    else if (strcmp(q->op, "<=") == 0) answer = (x <= y);
    else if (strcmp(q->op, ">=") == 0) answer = (x >= y);
    else if (strcmp(q->op, "==") == 0) answer = (x == y);
    else if (strcmp(q->op, "!=") == 0) answer = (x != y);
    else return 0;

    sprintf(q->arg1, "%d", answer);
    strcpy(q->arg2, "");
    strcpy(q->op, "=");
    return 1;
}

/* 2. carry a known number down to the instructions that follow,
      and stop as soon as that name is given a new value           */
static void propagate(const char *name, const char *value, int from) {
    int i;
    for (i = from; i < codeCount; i++) {
        if (strcmp(code[i].arg1, name) == 0) strcpy(code[i].arg1, value);
        if (strcmp(code[i].arg2, name) == 0) strcpy(code[i].arg2, value);
        if (strcmp(code[i].result, name) == 0) return;
    }
}

/* 3. is this name read by any other instruction? */
static int isUsed(const char *name, int skip) {
    int i;
    for (i = 0; i < codeCount; i++) {
        if (i == skip) continue;
        if (strcmp(code[i].arg1, name) == 0) return 1;
        if (strcmp(code[i].arg2, name) == 0) return 1;
    }
    return 0;
}

static void runOptimizer(void) {
    int i, j, changed = 1;

    while (changed == 1) {
        changed = 0;

        for (i = 0; i < codeCount; i++) {
            if (fold(&code[i]) == 1) changed = 1;
            if (strcmp(code[i].op, "=") == 0 && isNumber(code[i].arg1) == 1)
                propagate(code[i].result, code[i].arg1, i + 1);
        }
        if (changed == 1) continue;

        for (i = 0; i < codeCount; i++) {              /* delete dead temporaries */
            if (isTemp(code[i].result) == 0) continue;
            if (isUsed(code[i].result, i) == 0) {
                for (j = i; j < codeCount - 1; j++) code[j] = code[j + 1];
                codeCount--;
                i--;
                changed = 1;
            }
        }
    }
}

/* =====================================================================
   PART 8  -  PHASE 6 : TARGET CODE
   Assembly like code for an imaginary machine with two registers.
   It is only for showing, it does not really run anywhere.
   ===================================================================== */
static const char *mathName(const char *op) {
    if (strcmp(op, "+") == 0) return "ADD";
    if (strcmp(op, "-") == 0) return "SUB";
    if (strcmp(op, "*") == 0) return "MUL";
    if (strcmp(op, "/") == 0) return "DIV";
    if (strcmp(op, "%") == 0) return "MOD";
    return "";
}

static const char *setName(const char *op) {
    if (strcmp(op, "<")  == 0) return "SETLT";
    if (strcmp(op, ">")  == 0) return "SETGT";
    if (strcmp(op, "<=") == 0) return "SETLE";
    if (strcmp(op, ">=") == 0) return "SETGE";
    if (strcmp(op, "==") == 0) return "SETEQ";
    if (strcmp(op, "!=") == 0) return "SETNE";
    return "";
}

static void runTarget(void) {
    int i, count = 0;

    outPrint("; two registers are used: R1 and R2\r\n");
    outPrint("-----------------------------------------------------------\r\n");

    for (i = 0; i < codeCount; i++) {
        if (strcmp(code[i].op, "=") == 0) {
            outPrint("    LOAD  R1, %s\r\n", code[i].arg1);
            outPrint("    STORE %s, R1\r\n", code[i].result);
            count += 2;
        }
        else if (strcmp(code[i].op, "NEG") == 0) {
            outPrint("    LOAD  R1, %s\r\n", code[i].arg1);
            outPrint("    NEG   R1\r\n");
            outPrint("    STORE %s, R1\r\n", code[i].result);
            count += 3;
        }
        else if (mathName(code[i].op)[0] != '\0') {
            outPrint("    LOAD  R1, %s\r\n", code[i].arg1);
            outPrint("    LOAD  R2, %s\r\n", code[i].arg2);
            outPrint("    %-5s R1, R2\r\n", mathName(code[i].op));
            outPrint("    STORE %s, R1\r\n", code[i].result);
            count += 4;
        }
        else if (setName(code[i].op)[0] != '\0') {
            outPrint("    LOAD  R1, %s\r\n", code[i].arg1);
            outPrint("    LOAD  R2, %s\r\n", code[i].arg2);
            outPrint("    CMP   R1, R2\r\n");
            outPrint("    %-5s R1\r\n", setName(code[i].op));
            outPrint("    STORE %s, R1\r\n", code[i].result);
            count += 5;
        }
    }
    outPrint("    HALT\r\n");
    outPrint("-----------------------------------------------------------\r\n");
    outPrint("Target instructions: %d\r\n", count + 1);
    stats.target = count + 1;
}

/* =====================================================================
   PART 9  -  PHASE 7 : ERROR REPORTING  and  the driver that runs
               all the phases one after another
   ===================================================================== */
static char treeBuf[MAX_OUT];
static char reportBuf[MAX_OUT];
static char statusBuf[120];

const char *reportText(void)    { return reportBuf; }
const char *parseTreeText(void) { return treeBuf; }
const char *statusText(void)    { return statusBuf; }

static void banner(const char *title) {
    outPrint("\r\n========== %s ==========\r\n", title);
}

static void listErrors(void) {
    int i;
    banner("ERROR LIST");
    for (i = 0; i < errorTotal; i++) {
        outPrint("%d) %s ERROR\r\n", i + 1, errorList[i].phase);
        outPrint("   Line %d: %s\r\n", errorList[i].line, errorList[i].message);
    }
}

void compileSource(const char *src) {
    int root, before;

    errorTotal = 0;
    memset(&stats, 0, sizeof(stats));
    treeBuf[0] = '\0';
    outClear();

    /* ---------- PHASE 1 ---------- */
    runLexer(src);
    stats.tokens = tokCount;
    stats.lexErr = errCountOf("LEXICAL");

    banner("PHASE 1 : LEXICAL ANALYSIS");
    showTokens();
    if (stats.lexErr == 0) outPrint("Lexical Analysis Successful\r\n");
    else outPrint("Lexical Analysis found %d error(s)\r\n", stats.lexErr);

    /* ---------- PHASE 2 ---------- */
    root = runParser();
    stats.nodes  = nodeCount;
    stats.synErr = errCountOf("SYNTAX");

    banner("PHASE 2 : SYNTAX ANALYSIS");
    if (stats.synErr == 0) outPrint("Syntax Analysis Successful\r\n");
    else outPrint("Syntax Analysis found %d error(s) - see the error list below\r\n",
                  stats.synErr);

    /* ---------- the parse tree, also copied into its own panel ---------- */
    banner("PARSE TREE");
    {
        int start = outLen;
        drawTree(root, "", 1, 1);
        outPrint("\r\nNodes in the tree: %d\r\n", nodeCount);
        strncpy(treeBuf, outBuf + start, MAX_OUT - 1);
        treeBuf[MAX_OUT - 1] = '\0';
    }

    /* ---------- PHASE 3 ---------- */
    runSemantic(root);
    stats.symbols = symbolCount;
    stats.semErr  = errCountOf("SEMANTIC");

    banner("PHASE 3 : SEMANTIC ANALYSIS");
    showSymbolTable();
    if (stats.semErr == 0) outPrint("No semantic errors found.\r\n");
    else outPrint("Semantic Analysis found %d error(s) - see the error list below\r\n",
                  stats.semErr);

    stats.total = errorTotal;

    if (errorTotal > 0) {                    /* ---------- PHASE 7 ---------- */
        outPrint("\r\nPhases 4, 5 and 6 are skipped because errors were found.\r\n");
        listErrors();
        banner("COMPILATION RESULT");
        outPrint("Compilation Failed\r\n%d error(s) found\r\n", errorTotal);
        sprintf(statusBuf, "Compilation Failed - %d error(s)", errorTotal);
        strncpy(reportBuf, outBuf, MAX_OUT - 1);
        reportBuf[MAX_OUT - 1] = '\0';
        return;
    }

    /* ---------- PHASE 4 ---------- */
    runIntermediate(root);
    before = codeCount;
    stats.before = before;
    banner("PHASE 4 : INTERMEDIATE CODE (THREE ADDRESS CODE)");
    showCode();

    /* ---------- PHASE 5 ---------- */
    runOptimizer();
    stats.after = codeCount;
    banner("PHASE 5 : OPTIMIZED CODE");
    showCode();
    outPrint("Before optimization: %d instructions\r\n", before);
    outPrint("After  optimization: %d instructions\r\n", codeCount);
    outPrint("Removed: %d instruction(s)\r\n", before - codeCount);

    /* ---------- PHASE 6 ---------- */
    banner("PHASE 6 : TARGET CODE (EDUCATIONAL ASSEMBLY)");
    runTarget();

    /* ---------- PHASE 7 ---------- */
    banner("COMPILATION RESULT");
    outPrint("Compilation Successful\r\n");
    outPrint("No errors found. All 6 phases finished.\r\n");
    sprintf(statusBuf, "Compilation Successful - %d tokens, %d nodes, %d instructions",
            tokCount, nodeCount, codeCount);

    strncpy(reportBuf, outBuf, MAX_OUT - 1);
    reportBuf[MAX_OUT - 1] = '\0';
}
