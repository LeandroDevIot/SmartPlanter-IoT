QT += widgets 3dcore 3drender 3dinput 3dlogic 3dextras mqtt charts sql

CONFIG += c++17

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    mqttclient.cpp \
    plantarepository.cpp

HEADERS += \
    mainwindow.h \
    mqttclient.h \
    plantarepository.h

FORMS += \
    mainwindow.ui

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    recursos.qrc