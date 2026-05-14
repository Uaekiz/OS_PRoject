#include "../common/utils.h"

void *consumer_routine(void *arg) {
    ThreadData *t = (ThreadData *)arg;
    
    while (system_running) {
        msleep(t->wait_time_ms);
        
        double wait_start = get_time_ms();
        sem_wait(&t->src_buf->full);
        double wait_end = get_time_ms();
        t->total_wait_time += (wait_end - wait_start);
        
        if (!system_running) break;
        
        my_mutex_lock(t->id, &t->src_buf->mutex);
        
        int item = t->src_buf->data[t->src_buf->head];
        t->src_buf->head = (t->src_buf->head + 1) % t->src_buf->size;
        t->src_buf->count--;
        
        log_event("Consumer %s consumed %d from buffer %s", t->name, item, t->src_buf->name);
        t->items_processed++;
        
        my_mutex_unlock(t->id, &t->src_buf->mutex);
        sem_post(&t->src_buf->empty);
    }
    return NULL;
}