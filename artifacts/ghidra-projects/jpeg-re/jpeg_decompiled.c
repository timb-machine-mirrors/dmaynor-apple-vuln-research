// AppleJPEGDriver full decompilation
// 3 functions, crash LR at 0xfffffe0009210ae0

// [0] entry @ 0xffffff8000100000 (1 bytes)

/* WARNING: Control flow encountered bad instruction data */

void entry(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// [1] FUN_ffffff8000905ed4 @ 0xffffff8000905ed4 (1 bytes)

/* WARNING: Control flow encountered bad instruction data */

void FUN_ffffff8000905ed4(void)

{
                    /* WARNING: Bad instruction - Truncating control flow here */
  halt_baddata();
}



// [2] FUN_ffffff8002b145a8 @ 0xffffff8002b145a8 (4 bytes)

void FUN_ffffff8002b145a8(void)

{
  code *pcVar1;
  
                    /* WARNING: Does not return */
  pcVar1 = (code *)UndefinedInstructionException(0x5404,0xffffff8002b145a8);
  (*pcVar1)();
}



