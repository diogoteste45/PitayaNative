add_library(pitaya_gxp STATIC gxp.cpp usse.cpp texture.cpp shader_cache.cpp)
target_include_directories(pitaya_gxp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(NOT ANDROID)
  add_executable(upscale-plan-test upscale_plan_test.cpp)
  add_test(NAME upscale-plan-test COMMAND upscale-plan-test)
  add_executable(texture-test texture_test.cpp)
  target_link_libraries(texture-test PRIVATE pitaya_gxp)
  add_test(NAME texture-test COMMAND texture-test)
  add_executable(gxp-test gxp_test.cpp)
  target_link_libraries(gxp-test PRIVATE pitaya_gxp)
  add_test(NAME gxp-test COMMAND gxp-test)
  add_executable(usse-test usse_test.cpp)
  target_link_libraries(usse-test PRIVATE pitaya_gxp)
  add_test(NAME usse-test COMMAND usse-test "${CMAKE_CURRENT_BINARY_DIR}")
endif()
if(ANDROID)
  find_program(GLSLC glslc HINTS "${CMAKE_ANDROID_NDK}/shader-tools/linux-x86_64" "${ANDROID_NDK}/shader-tools/linux-x86_64" REQUIRED)
  add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/upscale_probe.spv"
    COMMAND "${GLSLC}" "${CMAKE_CURRENT_SOURCE_DIR}/upscale_probe.comp" -o "${CMAKE_CURRENT_BINARY_DIR}/upscale_probe.spv"
    DEPENDS upscale_probe.comp VERBATIM)
  foreach(stage easu rcas)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${stage}_comp.hpp"
      COMMAND "${GLSLC}" "${CMAKE_CURRENT_SOURCE_DIR}/${stage}.comp" -o "${CMAKE_CURRENT_BINARY_DIR}/${stage}.spv"
      COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_BINARY_DIR}/${stage}.spv" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${stage}_comp.hpp" "-DNAME=${stage}_comp" -P "${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake"
      DEPENDS "${stage}.comp" embed.cmake VERBATIM)
  endforeach()
  add_custom_target(upscale-probe-shader DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/upscale_probe.spv")
  foreach(program triangle frame probe)
  foreach(stage vert frag)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${program}_${stage}.hpp"
      COMMAND "${GLSLC}" "${CMAKE_CURRENT_SOURCE_DIR}/${program}.${stage}" -o "${CMAKE_CURRENT_BINARY_DIR}/${program}.${stage}.spv"
      COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_BINARY_DIR}/${program}.${stage}.spv" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${program}_${stage}.hpp" "-DNAME=${program}_${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake"
      DEPENDS "${program}.${stage}" embed.cmake VERBATIM)
  endforeach()
  endforeach()
  add_library(pitaya_offscreen STATIC offscreen_probe.cpp "${CMAKE_CURRENT_BINARY_DIR}/probe_vert.hpp" "${CMAKE_CURRENT_BINARY_DIR}/probe_frag.hpp")
  target_include_directories(pitaya_offscreen PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries(pitaya_offscreen PUBLIC vulkan)
  add_library(pitaya_vk STATIC triangle.cpp "${CMAKE_CURRENT_BINARY_DIR}/easu_comp.hpp" "${CMAKE_CURRENT_BINARY_DIR}/rcas_comp.hpp" "${CMAKE_CURRENT_BINARY_DIR}/triangle_vert.hpp" "${CMAKE_CURRENT_BINARY_DIR}/triangle_frag.hpp" "${CMAKE_CURRENT_BINARY_DIR}/frame_vert.hpp" "${CMAKE_CURRENT_BINARY_DIR}/frame_frag.hpp")
  add_dependencies(pitaya_vk upscale-probe-shader)
  target_include_directories(pitaya_vk PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_compile_definitions(pitaya_vk PRIVATE VK_USE_PLATFORM_ANDROID_KHR)
  target_link_libraries(pitaya_vk PUBLIC vulkan android log dl)
endif()
