#pragma once
#include <cstdio>
#include <cstdlib>
static int g_fail = 0;
#define CHECK(cond) do { if(!(cond)){ printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while(0)
#define CHECK_EQ(a,b) do { if(!((a)==(b))){ printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b); g_fail++; } } while(0)
#define RUN_DONE() do { if(g_fail){ printf("%d fallos\n", g_fail); return 1;} printf("OK\n"); return 0; } while(0)
