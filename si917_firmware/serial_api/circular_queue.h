#ifndef CIRCULAR_QUEUE_H__
#define CIRCULAR_QUEUE_H__

#include <stdint.h>
#include <stdbool.h>

#define CIRCULAR_QUEUE_LEN_MAX 15U

typedef struct Queue {
  uint16_t head;
  uint16_t count;
  uint16_t size;
  bool (*callback)(const struct Queue *queue, void *data);
  void* data[CIRCULAR_QUEUE_LEN_MAX];
} Queue_t;

typedef bool (*QueueOverflowCallback_t)(const Queue_t *queue, void *data);

//******************************************************************************
//                          FUNCTION PROTOTYPES
//******************************************************************************

bool queueInit(Queue_t *queue, uint16_t size);
bool queueAdd(Queue_t *queue, void *data);
bool queueOverflow(Queue_t *queue, QueueOverflowCallback_t callback);
void *queuePeek(Queue_t *queue);
void *queueRemove(Queue_t *queue);
bool queueIsEmpty(Queue_t *queue);
bool queueIsFull(Queue_t *queue);

#endif // CIRCULAR_QUEUE_H__