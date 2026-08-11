/* =====================================================================
   compiler.h  -  what the UI is allowed to use from the compiler.

   The compiler itself lives in compiler.c.  The window lives in ui.c.
   The window only calls compileSource() and then reads the three text
   results back, so the two parts stay completely separate.
   ===================================================================== */
#ifndef COMPILER_H
#define COMPILER_H

#define MAX_SRC      4000     /* longest program the user can type      */
#define MAX_TOKENS    600     /* how many tokens we can hold            */
#define MAX_NODES     600     /* how many parse tree nodes we can hold  */
#define MAX_CODE      400     /* how many 3-address instructions        */
#define MAX_SYMBOLS   100     /* how many variable names                */
#define MAX_ERRORS     40     /* how many errors we can report at once  */
#define MAX_OUT     40000     /* size of the report text                */
#define NAME_LEN       32     /* longest variable name                  */

/* numbers the window shows in the pipeline picture */
struct Stats {
    int tokens, nodes, symbols;
    int before, after;              /* instructions before / after optimizing */
    int target;                     /* how many assembly instructions came out */
    int lexErr, synErr, semErr, total;
};
extern struct Stats stats;

void        compileSource(const char *src);   /* runs all the phases */
const char *reportText(void);                 /* every phase, as text */
const char *parseTreeText(void);              /* only the parse tree */
const char *statusText(void);                 /* one short status line */

#endif
