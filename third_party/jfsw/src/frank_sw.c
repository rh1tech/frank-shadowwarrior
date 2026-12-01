// frank-sw: the game's side of the FRANK hooks (the engine's framehook.c on
// the host, the board's platform layer): the demo benchmark.
#include "compat.h"
#include "mytypes.h"

extern BOOL DemoRecording;
VOID DemoTerm(VOID);

// a demo being recorded is finished and closed before the host build exits
// (FRANK_QUIT_AT)
void frank_demo_close(void)
{
    if (DemoRecording)
        DemoTerm();
}

// the console's memlog: the engine cache (cache1d) in use, locked and
// unlocked (the unlocked part is what allocache may throw out)
typedef struct { void **hand; size_t leng; unsigned char *lock; } frank_cactype;
extern int cacnum;
extern frank_cactype cac[];

void frank_resource_totals(int *locked, int *purgeable)
{
    int i;
    *locked = *purgeable = 0;
    for (i = 0; i < cacnum; i++)
    {
        if (!cac[i].hand) continue;
        if (*cac[i].lock >= 200) *locked += (int)cac[i].leng;
        else *purgeable += (int)cac[i].leng;
    }
}
