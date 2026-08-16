cmake_minimum_required(VERSION 3.21)
project(AIChatAssistant VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# 命令行编译时指定: -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64
set(CMAKE_PREFIX_PATH "C:/Qt/6.11.1/mingw_64" CACHE PATH "Qt 安装路径")
find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql Concurrent)

set(COMMON_SOURCES
    src/common/Protocol.cpp
    src/common/Protocol.h
    src/common/Config.cpp
    src/common/Config.h
)

set(SERVER_SOURCES
    src/server/main_server.cpp
    src/server/ChatServer.cpp
    src/server/ChatServer.h
    src/server/AiProxy.cpp
    src/server/AiProxy.h
)

set(CLIENT_SOURCES
    resources.qrc
    src/client/main_client.cpp
    src/client/ChatClient.cpp
    src/client/ChatClient.h
    src/client/ChatSession.cpp
    src/client/ChatSession.h
    src/common/CryptoUtil.cpp
    src/common/CryptoUtil.h
    src/database/DatabaseManager.cpp
    src/database/DatabaseManager.h
    src/database/HistoryService.cpp
    src/database/HistoryService.h
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/ui/ConnectPage.cpp
    src/ui/ConnectPage.h
    src/ui/ChatWindow.cpp
    src/ui/ChatWindow.h
    src/ui/MessageBubble.cpp
    src/ui/MessageBubble.h
    src/ui/AvatarUtil.cpp
    src/ui/AvatarUtil.h
    src/ui/SuggestionBar.cpp
    src/ui/SuggestionBar.h
    src/ui/SidePanel.cpp
    src/ui/SidePanel.h
    src/ui/MarkdownRenderer.cpp
    src/ui/MarkdownRenderer.h
)

# ================= 服务器 =================
add_executable(ChatServer ${COMMON_SOURCES} ${SERVER_SOURCES})
target_include_directories(ChatServer PRIVATE src)
target_link_libraries(ChatServer PRIVATE Qt6::Core Qt6::Network)

# ================= 客户端 =================
add_executable(ChatClient ${COMMON_SOURCES} ${CLIENT_SOURCES})
target_include_directories(ChatClient PRIVATE src)
target_link_libraries(ChatClient PRIVATE Qt6::Widgets Qt6::Network Qt6::Sql Qt6::Concurrent)

if(MSVC)
    target_compile_options(ChatServer PRIVATE /W3 /utf-8)
    target_compile_options(ChatClient PRIVATE /W3 /utf-8)
else()
    target_compile_options(ChatServer PRIVATE -Wall -Wextra)
    target_compile_options(ChatClient PRIVATE -Wall -Wextra)
endif()

# 把配置模板复制到输出目录，方便直接改
add_custom_command(TARGET ChatServer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/config.example.ini"
        $<TARGET_FILE_DIR:ChatServer>/config.example.ini
    COMMENT "复制 config.example.ini 到输出目录"
)
add_custom_command(TARGET ChatClient POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/config.example.ini"
        $<TARGET_FILE_DIR:ChatClient>/config.example.ini
    COMMENT "复制 config.example.ini 到输出目录"
)
