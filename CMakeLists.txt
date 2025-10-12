cmake_minimum_required(VERSION 3.10)
cmake_policy(SET CMP0072 NEW)

project(simples)

add_subdirectory(core)
# add_subdirectory(main)
# add_subdirectory(texture)
# add_subdirectory(multi_texture)
# add_subdirectory(camera)
add_subdirectory(basic_ssao)
add_subdirectory(deferred)
add_subdirectory(shadow)
add_subdirectory(csshadow)
 



