@echo off
call emcc src/main.c src/mips.c src/lex.yy.c src/yac.tab.c -O2 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createBisdak -sEXPORTED_FUNCTIONS="['_bisdak_run']" -sEXPORTED_RUNTIME_METHODS="['ccall']" -sALLOW_MEMORY_GROWTH=1 -o public/bisdak.js
