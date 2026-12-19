cmake_minimum_required(VERSION 3.16)
project(RailGuardOS VERSION 1.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

include_directories(
    app
    module1-242782
    module2-242713
    module3-242767
)

add_executable(signal_switch module1-242782/signal_switch.c)
add_executable(train_worker module2-242713/train_worker.c)
add_executable(schedule_gen module3-242767/schedule_gen.c)

qt_add_executable(railguard
    app/main.cpp
    app/bubble_widgets.h
    app/chart_widget.h
    app/track_canvas.h
    app/platform_bay_widget.h
    app/dispatch_queue_widget.h
    module1-242782/signalling_engine.h
    module1-242782/signalling_engine.cpp
    module1-242782/signalling_tab.h
    module1-242782/signalling_tab.cpp
    module2-242713/platforms_engine.h
    module2-242713/platforms_engine.cpp
    module2-242713/platforms_tab.h
    module2-242713/platforms_tab.cpp
    module3-242767/timetable_engine.h
    module3-242767/timetable_engine.cpp
    module3-242767/timetable_tab.h
    module3-242767/timetable_tab.cpp
)

target_link_libraries(railguard PRIVATE Qt6::Widgets pthread)
