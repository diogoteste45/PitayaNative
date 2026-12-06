if(ANDROID)
  find_program(GLSLC glslc HINTS "${CMAKE_ANDROID_NDK}/shader-tools/linux-x86_64" "${ANDROID_NDK}/shader-tools/linux-x86_64" REQUIRED)
  foreach(stage vert frag)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/triangle_${stage}.hpp"
      COMMAND "${GLSLC}" "${CMAKE_CURRENT_SOURCE_DIR}/triangle.${stage}" -o "${CMAKE_CURRENT_BINARY_DIR}/triangle.${stage}.spv"
      COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_BINARY_DIR}/triangle.${stage}.spv" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/triangle_${stage}.hpp" "-DNAME=triangle_${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake"
      DEPENDS "triangle.${stage}" embed.cmake VERBATIM)
  endforeach()
  add_library(pitaya_vk STATIC triangle.cpp "${CMAKE_CURRENT_BINARY_DIR}/triangle_vert.hpp" "${CMAKE_CURRENT_BINARY_DIR}/triangle_frag.hpp")
  target_include_directories(pitaya_vk PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_compile_definitions(pitaya_vk PRIVATE VK_USE_PLATFORM_ANDROID_KHR)
  target_link_libraries(pitaya_vk PUBLIC vulkan android log)
endif()
