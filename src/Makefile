##############################################################################
##
##  Console Reader Tool - Read console output from another process by PID
##
##  Based on Microsoft Research Detours Package
##
##############################################################################

!include ..\common.mak

LIBS=$(LIBS) kernel32.lib user32.lib

##############################################################################

all: dirs \
    $(BIND)\consoleread.exe \
!IF $(DETOURS_SOURCE_BROWSING)==1
    $(OBJD)\consoleread.bsc \
!ENDIF

##############################################################################

dirs:
    @if not exist $(BIND) mkdir $(BIND) && echo.   Created $(BIND)
    @if not exist $(OBJD) mkdir $(OBJD) && echo.   Created $(OBJD)

$(OBJD)\consoleread.obj : consoleread.cpp

$(BIND)\consoleread.exe : $(OBJD)\consoleread.obj
    cl $(CFLAGS) /Fe$@ /Fd$(@R).pdb $(OBJD)\consoleread.obj \
        /link $(LINKFLAGS) $(LIBS) \
        /subsystem:console

$(OBJD)\consoleread.bsc : $(OBJD)\consoleread.obj
    bscmake /v /n /o $@ $(OBJD)\consoleread.sbr

##############################################################################

clean:
    -del *~ 2>nul
    -del $(BIND)\consoleread.* 2>nul
    -rmdir /q /s $(OBJD) 2>nul

realclean: clean
    -rmdir /q /s $(OBJDS) 2>nul

##############################################################################

test: all
    @echo -------- ConsoleRead Tool Test ---------------------
    @echo Run: $(BIND)\consoleread.exe -h
    $(BIND)\consoleread.exe -h

################################################################# End of File.

