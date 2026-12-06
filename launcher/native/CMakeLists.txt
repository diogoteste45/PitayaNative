find_package(game-activity REQUIRED CONFIG)
add_library(pitaya_android SHARED android.cpp)
target_link_libraries(pitaya_android PRIVATE pitaya_recomp pitaya_hle pitaya_vk game-activity::game-activity_static android log)
target_link_options(pitaya_android PRIVATE "-Wl,-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode")
