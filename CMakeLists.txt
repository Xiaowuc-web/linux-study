cmake_minimum_required(VERSION 3.20)

project(LinuxStudy LANGUAGES C)

set(CMAKE_C_STANDARD 11)

# test 没有 .c 后缀，显式指定其为 C 源文件。
set_source_files_properties(study_test/test PROPERTIES LANGUAGE C)

add_executable(test_app study_test/test)
add_executable(tcp_server_lab study_test/tcp_server_lab.c)
add_executable(tcp_test study_test/tcp.test.c)
add_executable(udp_server study_test/udp_server.c)
add_executable(udp_client study_test/udp_client.c)
add_executable(poll_server study_test/poll_server.c)
add_executable(epoll_server study_test/epoll_server.c)
