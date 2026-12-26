void nativeInit(void);
__declspec(dllexport) void go(void){nativeInit();}
int __stdcall DllMain(void*h,unsigned r,void*p){return 1;}
