# The socket drivers in C, beside the asm: the loopback driver (Loopback)
# and the TCP/IP driver (TCPIP).  PPP follows.
add_subdirectory(Loopback)
add_subdirectory(TCPIP)
add_subdirectory(PPP)
add_subdirectory(IRLAP)
