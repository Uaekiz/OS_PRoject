#include "../common/utils.h"

void *producer_routine(void *arg) {
    ThreadData *t = (ThreadData *)arg;
    int item_val = 1;
    
    while (system_running) {
        msleep(t->wait_time_ms);
        
        double wait_start = get_time_ms();
        sem_wait(&t->dest_buf->empty);
        double wait_end = get_time_ms();
        t->total_wait_time += (wait_end - wait_start);
        
        if (!system_running) break;
        
        my_mutex_lock(t->id, &t->dest_buf->mutex);
        
        t->dest_buf->data[t->dest_buf->tail] = item_val++;
        t->dest_buf->tail = (t->dest_buf->tail + 1) % t->dest_buf->size;
        t->dest_buf->count++;
        
        log_event("Producer %s produced %d to buffer %s", t->name, item_val-1, t->dest_buf->name);
        t->items_processed++;
        
        my_mutex_unlock(t->id, &t->dest_buf->mutex);
        sem_post(&t->dest_buf->full);
    }
    return NULL;
}

void *transfer_routine(void *arg) {
    ThreadData *t = (ThreadData *)arg;
    
    while (system_running) {
        msleep(t->wait_time_ms);
        
        // Consume from src
        double wait_start = get_time_ms();
        sem_wait(&t->src_buf->full);
        double wait_end = get_time_ms();
        t->total_wait_time += (wait_end - wait_start);
        
        if (!system_running) break;
        
        my_mutex_lock(t->id, &t->src_buf->mutex);
        int item = t->src_buf->data[t->src_buf->head];
        t->src_buf->head = (t->src_buf->head + 1) % t->src_buf->size;
        t->src_buf->count--;
        log_event("Transfer %s consumed %d from %s", t->name, item, t->src_buf->name);
        my_mutex_unlock(t->id, &t->src_buf->mutex);
        sem_post(&t->src_buf->empty);
        
        // Produce to dest
        wait_start = get_time_ms();
        sem_wait(&t->dest_buf->empty);
        wait_end = get_time_ms();
        t->total_wait_time += (wait_end - wait_start);
        
        if (!system_running) break;
        
        my_mutex_lock(t->id, &t->dest_buf->mutex);
        t->dest_buf->data[t->dest_buf->tail] = item;
        t->dest_buf->tail = (t->dest_buf->tail + 1) % t->dest_buf->size;
        t->dest_buf->count++;
        log_event("Transfer %s produced %d to %s", t->name, item, t->dest_buf->name);
        t->items_processed++;
        my_mutex_unlock(t->id, &t->dest_buf->mutex);
        sem_post(&t->dest_buf->full);
    }
    return NULL;
}