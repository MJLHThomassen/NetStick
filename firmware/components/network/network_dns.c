// A DNS message has a header of 12 bytes, and then the question:
//   bytes 0-1    number of the question, the answer needs the same one
//   bytes 2-3    flags
//   bytes 4-5    number of questions
//   bytes 6-7    number of answers
//   bytes 8-11   numbers of other parts, that we don't use
//   bytes 12-... the name, then 2 bytes for the type and 2 bytes for the class
#include "network_dns.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include "network.h"

#define TASK_STACK_SIZE 3584
#define TASK_PRIORITY   3
#define DNS_PORT        53
#define MESSAGE_SIZE    512
#define HEADER_SIZE     12
#define ERROR_DELAY_MS  100

#define FLAG_IS_ANSWER    0x80 // in byte 2
#define FLAGS_OPERATION   0x78 // in byte 2, 0 is a normal question
#define FLAG_WANT_FORWARD 0x01 // in byte 2, has to be the same in the answer
#define FLAG_CAN_FORWARD  0x80 // in byte 3
#define LABEL_IS_POINTER  0xC0
#define TYPE_IPV4_ADDRESS 1

static const char* TAG = "network_dns";

static bool s_is_started;

// The answer: "that name has the address 192.168.4.1".
static const uint8_t s_answer[] = {
    0xC0,
    0x0C, // the name is the same as in the question, at byte 12
    0x00,
    0x01, // type: IPv4 address
    0x00,
    0x01, // class: internet
    0x00,
    0x00,
    0x00,
    0x3C, // the answer can be used for 60 seconds
    0x00,
    0x04, // the address has 4 bytes
    192,
    168,
    4,
    1,
};

static uint16_t read_number(const uint8_t* bytes)
{
    return (uint16_t)((bytes[0] << 8) | bytes[1]);
}

/**
 * @brief Check if this is a normal message with one question.
 */
static bool is_question(const uint8_t* message, size_t length)
{
    if (length < HEADER_SIZE)
    {
        return false;
    }

    return (message[2] & (FLAG_IS_ANSWER | FLAGS_OPERATION)) == 0 && read_number(&message[4]) == 1;
}

/**
 * @brief Find the end of the name in the question.
 *
 * A name has parts, like "example" and "com". Every part starts with its length. The last part has
 * the length 0.
 *
 * @return The position after the name, or 0 if the name is wrong
 */
static size_t find_name_end(const uint8_t* message, size_t length)
{
    size_t position = HEADER_SIZE;

    while (position < length)
    {
        uint8_t part_length = message[position];

        if (part_length == 0)
        {
            return position + 1;
        }

        if ((part_length & LABEL_IS_POINTER) != 0)
        {
            return 0;
        }

        position += 1 + (size_t)part_length;
    }

    return 0;
}

/**
 * @brief Turn a question into an answer.
 *
 * @param[in,out] message The question. Has room for MESSAGE_SIZE bytes.
 * @param[in] length Length of the question
 *
 * @return Length of the answer, or 0 to ignore the question
 */
static size_t make_answer(uint8_t* message, size_t length)
{
    if (!is_question(message, length))
    {
        return 0;
    }

    size_t name_end = find_name_end(message, length);
    size_t question_end = name_end + 4; // the type and the class
    if (name_end == 0 || question_end > length || question_end + sizeof(s_answer) > MESSAGE_SIZE)
    {
        return 0;
    }

    bool has_answer = read_number(&message[name_end]) == TYPE_IPV4_ADDRESS;

    message[2] = FLAG_IS_ANSWER | (message[2] & FLAG_WANT_FORWARD);
    message[3] = FLAG_CAN_FORWARD;
    message[6] = 0;
    message[7] = has_answer ? 1 : 0;
    memset(&message[8], 0, 4);

    if (!has_answer)
    {
        return question_end;
    }

    memcpy(&message[question_end], s_answer, sizeof(s_answer));
    return question_end + sizeof(s_answer);
}

/**
 * @brief Open a socket that receives DNS questions.
 *
 * @return The socket, or -1 if it doesn't work
 */
static int open_socket(void)
{
    int dns_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (dns_socket < 0)
    {
        return -1;
    }

    const struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(DNS_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if (bind(dns_socket, (const struct sockaddr*)&address, sizeof(address)) < 0)
    {
        close(dns_socket);
        return -1;
    }

    return dns_socket;
}

/**
 * @brief Wait for one question and answer it.
 */
static void answer_question(int dns_socket)
{
    static uint8_t message[MESSAGE_SIZE];
    struct sockaddr_in sender;
    socklen_t sender_size = sizeof(sender);

    int length =
        recvfrom(dns_socket, message, sizeof(message), 0, (struct sockaddr*)&sender, &sender_size);

    if (length <= 0)
    {
        vTaskDelay(pdMS_TO_TICKS(ERROR_DELAY_MS));
        return;
    }

    if (network_get_state() != NETWORK_STATE_SETUP)
    {
        return; // don't answer questions on the user's own network
    }

    size_t answer_length = make_answer(message, (size_t)length);
    if (answer_length > 0)
    {
        sendto(dns_socket, message, answer_length, 0, (struct sockaddr*)&sender, sender_size);
    }
}

static void network_dns_task(void* argument)
{
    int dns_socket = open_socket();
    if (dns_socket < 0)
    {
        ESP_LOGE(TAG, "can't start DNS for the setup page");
        vTaskDelete(NULL);
    }

    for (;;)
    {
        answer_question(dns_socket);
    }
}

void network_dns_start(void)
{
    if (s_is_started)
    {
        return;
    }

    BaseType_t result =
        xTaskCreate(network_dns_task, "network_dns", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    s_is_started = result == pdPASS;
}
