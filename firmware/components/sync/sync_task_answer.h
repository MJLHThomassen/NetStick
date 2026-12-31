#ifndef SYNC_TASK_ANSWER_H
#define SYNC_TASK_ANSWER_H

#define SYNC_TASK_ID_SIZE         33
#define SYNC_TASK_ANSWER_URL_SIZE (sizeof("/api/device/tasks/") + SYNC_TASK_ID_SIZE)

/**
 * @brief Make the address where the answer of a task goes.
 *
 * @param[in] id The id of the task
 * @param[out] url Gets the address. Has room for SYNC_TASK_ANSWER_URL_SIZE bytes.
 */
void sync_task_answer_make_url(const char* id, char* url);

/**
 * @brief Tell the server that a task is done.
 *
 * If this fails, the server sends the task again.
 *
 * @param[in] id The id of the task
 * @param[in] problem A message for the user, or NULL if it worked
 *
 * @return The HTTP status code, or SERVER_CLIENT_NO_ANSWER
 */
int sync_task_answer_send(const char* id, const char* problem);

#endif // SYNC_TASK_ANSWER_H
