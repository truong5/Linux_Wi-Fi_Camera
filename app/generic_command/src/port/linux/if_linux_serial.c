/*******************************************************************************
 * @file if_linux_serial.c
 * @brief Serial communication implementation for the SL SI917 device.
 *
********************************************************************************
* # License
* <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
********************************************************************************
*
* The licensor of this software is Silicon Laboratories Inc. Your use of this
* software is governed by the terms of Silicon Labs Master Software License
* Agreement (MSLA) available at
* www.silabs.com/about-us/legal/master-software-license-agreement. This
* software is distributed to you in Source Code format and is governed by the
* sections of the MSLA applicable to Source Code.
*
*******************************************************************************/

// -----------------------------------------------------------------------------
// Includes
// -----------------------------------------------------------------------------

#include <poll.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include "if_ioctl_id.h"
#include "if_generic_command.h"
#include "if_connection_handler.h"
#include "if_serial_framework.h"
#include "if_port_timer.h"

/**************************************************************************/ /**
 * @addtogroup generic_command_api_on_t31 Generic Command API on T31
 * @{
 */

//*****************************************************************************
//                              LOCAL VARIABLES
//*****************************************************************************

static int s_ifi_si917_dev_character_fd;
static int s_ifi_sysfs_fd;
static struct pollfd s_ifi_sysfs_pfd;

//*****************************************************************************
//                              FUNCTION
//*****************************************************************************

/**
 * @brief Print the content of a buffer in hexadecimal format.
 * 
 * @param data Pointer to the buffer.
 * @param length Length of the buffer.
 * @details Iterates through the buffer and prints each byte in hexadecimal notation.
 */
void ifi_print_buffer(const unsigned char *data, int length)
{
#if IF_DEBUG
    IF_PRINT_DEBUG("Buffer content: ");
    for (int idx = 0; idx < length; idx++) {
        IF_PRINT_DEBUG("0x%02X ", data[idx]);
    }
    IF_PRINT_DEBUG("\n");
#else
    (void)data;
    (void)length;
#endif
}

/**
 * @brief Initialize the serial device.
 * 
 * @return File descriptor of the device, or -1 on failure.
 * @details Opens the device file for read/write and sets the global file descriptor.
 */
int ifi_serial_init(void)
{
    // Open event file.
    s_ifi_sysfs_fd = open(IF_EVENT_FILE, O_RDWR );
    if (s_ifi_sysfs_fd < 0) {
        perror("Failed to open event file");
        exit(EXIT_FAILURE);
    }
    
    // Reset file offset
    if (lseek(s_ifi_sysfs_fd, 0, SEEK_SET) == -1) {
        perror("Failed to reset sysfs file offset");
        exit(EXIT_FAILURE);
    }

    // Set the attribute file to IF_INVALID_COM
    unsigned char sysfs_no_data = IF_INVALID_COM;
    if (write(s_ifi_sysfs_fd, &sysfs_no_data, 1) != 1) {
        perror("Failed to write sysfs file");
        exit(EXIT_FAILURE);
    }

    // Initialize pollfd structure.
    s_ifi_sysfs_pfd.fd = s_ifi_sysfs_fd;
    s_ifi_sysfs_pfd.events = POLLPRI;
    
    s_ifi_si917_dev_character_fd = open(IF_DEV_CHARACTER_FILE, O_RDWR);
    if (s_ifi_si917_dev_character_fd < 0) {
        perror("Failed to open device character file");
    }
    return s_ifi_si917_dev_character_fd;
}

/**
 * @brief Resets the sysfs file descriptor.
 * 
 * Closes and reopens the sysfs file descriptor to reset its state.
 */
 void ifi_serial_reset_sysfs_fd(void)
{
    // Reset file offset
    if (lseek(s_ifi_sysfs_fd, 0, SEEK_SET) == -1) {
        perror("Failed to reset sysfs file offset");
        exit(EXIT_FAILURE);
    }
}

/**
 * @brief Close the serial device.
 * 
 * @details Closes the global file descriptor associated with the serial device.
 */
void ifi_serial_close(void)
{

    close(s_ifi_sysfs_fd);
    close(s_ifi_si917_dev_character_fd);
}

/**
 * @brief Restart the serial device.
 * 
 * @return File descriptor of the device, or -1 on failure.
 * @details First closes the current serial connection then reinitializes it.
 */
int if_serial_restart(void)
{
    ifi_serial_close();
    return ifi_serial_init();
}

/**
 * @brief Send a single byte to the serial device.
 * 
 * @param c Byte to send.
 * @details Invokes ifi_serial_put_buffer to handle the transmission.
 */
void ifi_serial_put_byte(unsigned char c)
{
    ifi_serial_put_buffer(&c, 1);
}

/**
 * @brief Send a buffer of data to the serial device.
 * 
 * @param data Pointer to the data buffer.
 * @param len Length of the data buffer.
 * @details Prepend the command ID (converted to network byte order) to the original data and send via IOCTL.
 * @warning Exits the program if memory allocation or IOCTL operation fails.
 */
 void ifi_serial_put_buffer(const unsigned char *data, int len)
 {
    int ret;
    if_buffer_info_t cmd_info;
    int header_size = sizeof(unsigned int);
    unsigned short buffer_size = (unsigned short)(header_size + len);

    unsigned char *extended = malloc(buffer_size);
    if (!extended) {
        perror("Failed to allocate memory for extended buffer");
        exit(EXIT_FAILURE);
    }

    // Prepend the htonl'd command ID into the buffer.
    unsigned int network_cmd = htonl(IF_IOCTL_ID_SERIAL_API);
    memcpy(extended, &network_cmd, header_size);

    // Copy the original data after the header.
    memcpy(extended + header_size, data, len);

    // Set the structure payload length to the original data length
    cmd_info.length = buffer_size;
    cmd_info.buffer = extended;

    IF_PRINT_DEBUG("Extended Buffer: command 0x%X, original length %d, "
                "total buffer size %d\n",
           IF_IOCTL_ID_SERIAL_API, len, cmd_info.length);
    // ifi_print_buffer(cmd_info.buffer, cmd_info.length);

    ret = ioctl(s_ifi_si917_dev_character_fd, IF_IOCTL_ID_SERIAL_API, &cmd_info);
    if (ret < 0) {
        perror("Failed to send IOCTL command");
        free(extended);
        close(s_ifi_si917_dev_character_fd);
        exit(EXIT_FAILURE);
    }
    if (data[IF_SOF_POS] == SOF) {
        IF_GENERIC_COMMAND_LOG_PRINTF("Sent command 0x%X successfully\n", data[IF_CMD_POS]);
    }

    free(extended);
}

/**
 * @brief Check if there is data available on the serial device.
 * 
 * @return 1 if data is available, 0 otherwise.
 * @details Uses the poll() system call with a 1000ms timeout to detect incoming data.
 */
int ifi_serial_check(void)
{
    int ret = poll(&s_ifi_sysfs_pfd, 1, 1000); // Poll with a 1000ms timeout
    if (ret < 0) {
        perror("poll()");
        return 0;
    } else if (ret > 0 && (s_ifi_sysfs_pfd.revents & POLLPRI)) {
        IF_PRINT_DEBUG("poll event on sysfs file\n");
        return 1;
    } else {
        return 0;
    }
}

/**
 * @brief Read a single byte from the serial device.
 * 
 * @return The byte read, or -1 on failure.
 * @details Utilizes ifi_serial_get_buffer to read one byte from the device.
 */
int ifi_serial_get_byte(void)
{
    IF_PRINT_DEBUG("ifi_serial_get_byte\n");
    unsigned char c;
    ifi_serial_get_buffer(&c, 1);
    return c;
}

/**
 * @brief Read a buffer of data from the serial device.
 * 
 * @param[out] data Pointer to the buffer where the data will be stored.
 * @param len Length of the buffer.
 * @return Number of bytes read, or -1 on failure.
 * @details Continuously attempts to read until the desired length is reached or an error occurs.
 */
int ifi_serial_get_buffer(unsigned char *data, int len)
{
    int num_bytes = 0;
    int count = 0;
    
    while (count < len) {
        IF_PRINT_DEBUG("read number byte: %d\n",len - count);
        num_bytes = read(s_ifi_sysfs_fd, data + count, len - count);
        if (num_bytes < 0) {
            perror("Serial Read Error");
            exit(EXIT_FAILURE);
        } else if (num_bytes == 0) {
            // Set the attribute file to IF_INVALID_COM
            unsigned char sysfs_no_data = IF_INVALID_COM;
            data[0] = IF_INVALID_COM;
            if (write(s_ifi_sysfs_fd, &sysfs_no_data, 1) != 1) {
                perror("Failed to write sysfs file");
                exit(EXIT_FAILURE);
            }
            break;
        }else {
            ifi_print_buffer(data,num_bytes);
        }
        count += num_bytes;
    }

    return count;
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */