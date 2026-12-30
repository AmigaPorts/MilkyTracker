#include <stdio.h>

#include <exec/types.h>
#include <exec/tasks.h>
#include <exec/memory.h>

#include <inline/exec.h>

#ifdef MILKY_GADTOOLS
// Leave space for the loader's largest frame (8 KiB), nested file
// identification, the editor call chain and the system libraries.
#define STACKSIZE 32768
#else
#define STACKSIZE 80000
#endif

extern struct ExecBase * SysBase;

struct StackSwapStruct MyStackSwap;
int MainReturn;

extern int main2(int argc, char *argv[]);

int main(int argc, char *argv[])
{
    struct Task *me = FindTask(NULL);
    ULONG currentstack = (ULONG) me->tc_SPUpper - (ULONG) me->tc_SPLower;

    if (currentstack < STACKSIZE) {
        ULONG * MyStack;
        
        if (MyStack = (ULONG *) AllocVec(STACKSIZE, MEMF_PUBLIC)) {
            MyStackSwap.stk_Lower = MyStack;
            MyStackSwap.stk_Upper = (ULONG)MyStack + STACKSIZE;
            MyStackSwap.stk_Pointer = (void *)(MyStackSwap.stk_Upper - 16);
            StackSwap(&MyStackSwap);

            /* From here until the second StackSwap() call, the local variables
               within this function are off-limits (unless your compiler accesses
               them through a register other than A7 with a stack-frame) */

            MainReturn = main2(argc, argv);

            // main2 arguments must have been popped here. See add_amiga_stack_swap.

            StackSwap(&MyStackSwap);

            /* Now locals can be accessed again */
            FreeVec(MyStack);
        } else {
            printf("Error: Can't allocate new stack!\n");
            return 20;
        }

        return MainReturn;
    }

    return main2(argc, argv);
}
