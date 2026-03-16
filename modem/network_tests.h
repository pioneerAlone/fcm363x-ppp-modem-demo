/**
 * @file network_tests.h
 *
 * @brief Network connectivity and performance tests
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef NETWORK_TESTS_H
#define NETWORK_TESTS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * Configuration Macros (modify in network_tests.c)
 ******************************************************************************/

/* 
 * TCP/UDP Speed Test Server Configuration
 * 
 * These macros define the server used for TCP download and UDP upload speed tests.
 * The default server is iperf.he.net (65.19.167.36), which is a public iperf3 server.
 * 
 * Note: Public servers may not always be available or may have rate limits.
 * For production use, it's recommended to set up your own iperf3 server and modify these macros.
 * 
 * To set up your own iperf3 server:
 *   iperf3 -s -p 5201  (for TCP)
 *   iperf3 -s -p 5201  (for UDP)
 * 
 * Then modify the macros below to point to your server.
 */

/*******************************************************************************
 * Public Functions
 ******************************************************************************/

/*******************************************************************************
 * Public Functions
 ******************************************************************************/

/*!
 * @brief Perform DNS resolution test
 *
 * @param hostname The hostname to resolve (e.g., "www.baidu.com")
 */
void Network_Test_DNS(const char *hostname);

/*!
 * @brief Perform ping test to a host
 *
 * @param host The host IP address or hostname to ping
 */
void Network_Test_Ping(const char *host);

/*!
 * @brief Perform TCP download speed test
 *
 * @param host The server IP address or hostname
 * @param port The server port number
 */
void Network_Test_TCP_Download(const char *host, uint16_t port);

/*!
 * @brief Perform UDP upload speed test
 *
 * @param host The server IP address or hostname
 * @param port The server port number
 */
void Network_Test_UDP_Upload(const char *host, uint16_t port);

/*!
 * @brief Run all network tests
 *
 * This function runs a complete suite of network tests including:
 * - DNS resolution
 * - Ping connectivity
 * - TCP download speed
 * - UDP upload speed
 */
void Network_Test_RunAll(void);

/*!
 * @brief Test the log manager system with multi-threaded concurrency
 *
 * This function tests the log manager's thread safety and functionality by:
 * - Creating multiple tasks that log simultaneously
 * - Verifying all log levels work correctly
 * - Testing different modules
 * - Checking for any output corruption
 */
void Network_Test_LogManager(void);

#ifdef __cplusplus
}
#endif

#endif /* NETWORK_TESTS_H */