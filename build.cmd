@echo off
cl /nologo /utf-8 /std:c++20 /Zc:__cplusplus /permissive- /MD /EHsc /O2 /DNOMINMAX /DUNICODE /D_UNICODE /LD /I"%QTDIR%\include" /I"%QTDIR%\include\QtCore" /I"%QTDIR%\include\QtGui" /I"%QTDIR%\include\QtWidgets" /I"%QTDIR%\include\QtNetwork" "%~dp0dock.cpp" /link /LIBPATH:"%QTDIR%\lib" Qt6Widgets.lib Qt6Network.lib Qt6Gui.lib Qt6Core.lib /OUT:frontroom-multichat.dll

