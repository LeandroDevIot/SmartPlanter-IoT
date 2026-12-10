QT += widgets 3dcore 3drender 3dinput 3dextras mqtt

CONFIG += c++17

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    mqttclient.cpp

HEADERS += \
    mainwindow.h \
    mqttclient.h

FORMS += \
    mainwindow.ui

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    recursos.qrc