#ifndef UTILS_H
#define UTILS_H

#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

#define MAX_BUFFERS 10
#define MAX_THREADS 50
#define MAX_NAME_LEN 32
#define MAX_HELD_LOCKS 10

typedef struct {
    char name[MAX_NAME_LEN];
    int *data;
    int size;
    int count;
    int head;
    int tail;
    pthread_mutex_t mutex;
    sem_t empty;
    sem_t full;
} Buffer;

typedef enum { PRODUCER, CONSUMER, TRANSFER } ThreadType;

typedef struct {
    char name[MAX_NAME_LEN];
    ThreadType type;
    char src_name[MAX_NAME_LEN];
    char dest_name[MAX_NAME_LEN];
    Buffer *src_buf;
    Buffer *dest_buf;
    int wait_time_ms;
    
    // Performance metrics
    int items_processed;
    double total_wait_time;
    double total_block_time;
    
    pthread_t thread_id;
    int id; // index in global array
} ThreadData;

extern Buffer buffers[MAX_BUFFERS];
extern int num_buffers;

extern ThreadData threads[MAX_THREADS];
extern int num_threads;

extern int deadlock_count;
extern bool system_running;
extern int runtime_seconds; // <-- EKLENDI: Dinamik calisma suresi

// Timing utilities
double get_time_ms();
void msleep(int ms);

// Logging
void log_event(const char *format, ...);

// Mutex Wrappers for Deadlock Detection
void my_mutex_lock(int thread_id, pthread_mutex_t *m);
void my_mutex_unlock(int thread_id, pthread_mutex_t *m);

// Parsing
void parse_config(const char *filename);

// Core
Buffer *find_buffer(const char *name);

// Thread entry points
void *producer_routine(void *arg);
void *transfer_routine(void *arg);
void *consumer_routine(void *arg);
void *deadlock_detector(void *arg);

#endif