cmake_minimum_required(VERSION 3.20)

project(kanban_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Тот же Qt-кит, что и у основного проекта.
if(NOT DEFINED CMAKE_PREFIX_PATH)
  set(CMAKE_PREFIX_PATH "C:/Qt/6.9.2/mingw_64")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(kanban_demo
    src/main.cpp
    src/DemoData.h
    src/DemoData.cpp
    src/Theme.h
    src/Theme.cpp
    src/PartCard.h
    src/PartCard.cpp
    src/BoardColumn.h
    src/BoardColumn.cpp
    src/DetailPanel.h
    src/DetailPanel.cpp
    src/ReasonDialog.h
    src/ReasonDialog.cpp
    src/NewBatchDialog.h
    src/NewBatchDialog.cpp
    src/SummaryDialog.h
    src/SummaryDialog.cpp
    src/KanbanWindow.h
    src/KanbanWindow.cpp
)

target_link_libraries(kanban_demo PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

if(WIN32)
  target_link_libraries(kanban_demo PRIVATE shell32)
endif()
