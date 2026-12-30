cmake_minimum_required(VERSION 3.19)
project(LibraryClient LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

qt_add_executable(LibraryClient
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    apiclient.cpp
    apiclient.h
    readerwindow.cpp
    readerwindow.h
    adminwindow.cpp
    adminwindow.h
    bookbrowsepage.h bookbrowsepage.cpp
    bookdetaildialog.h bookdetaildialog.cpp
    myborrowpage.h myborrowpage.cpp
    bookmanagepage.h bookmanagepage.cpp
    bookeditdialog.h bookeditdialog.cpp
    categorymanagepage.h categorymanagepage.cpp
    borrowmanagepage.h borrowmanagepage.cpp
    profiledialog.h profiledialog.cpp
    readeditdialog.h readeditdialog.cpp
    readermanagepage.h readermanagepage.cpp
    myoverduepage.h myoverduepage.cpp
    overduemanagepage.h overduemanagepage.cpp
    statisticspage.h statisticspage.cpp
    chartwidget.h chartwidget.cpp
    dialogchrome.h
    statustagdelegate.h
    emptytablehelper.h
)

qt_add_resources(LibraryClient "app_assets"
    PREFIX "/assets"
    BASE "assets"
    FILES assets/booknest_cover.png
    assets/booknest_nav_banner.png
)

target_link_libraries(LibraryClient
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Network
)

install(TARGETS LibraryClient
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET LibraryClient
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
