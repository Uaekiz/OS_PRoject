#include "src/common/utils.h"

void *deadlock_maker_1(void *arg) {
    int id = *(int*)arg;
    msleep(5000); // Wait 5 seconds before inducing
    log_event("DL_Maker1 starting to induce deadlock...");
    my_mutex_lock(id, &buffers[0].mutex);
    msleep(100);
    my_mutex_lock(id, &buffers[1].mutex);
    // Never releases to ensure deadlock persists
    return NULL;
}

void *deadlock_maker_2(void *arg) {
    int id = *(int*)arg;
    msleep(5000);
    log_event("DL_Maker2 starting to induce deadlock...");
    my_mutex_lock(id, &buffers[1].mutex);
    msleep(100);
    my_mutex_lock(id, &buffers[0].mutex);
    // Never releases to ensure deadlock persists
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <config.txt> [deadlock_test]\n", argv[0]);
        return 1;
    }
    
    // EKLENDİ: Argüman kontrolü
    bool test_deadlock = false;
    if (argc >= 3 && strcmp(argv[2], "deadlock_test") == 0) {
        test_deadlock = true;
    }
    
    parse_config(argv[1]);
    
    for (int i = 0; i < num_threads; i++) {
        if (threads[i].type == TRANSFER) {
            threads[i].src_buf = find_buffer(threads[i].src_name);
            threads[i].dest_buf = find_buffer(threads[i].dest_name);
        } else {
            Buffer *b1 = find_buffer(threads[i].src_name);
            Buffer *b2 = find_buffer(threads[i].dest_name);
            
            if (b1) {
                threads[i].type = CONSUMER;
                threads[i].src_buf = b1;
                strcpy(threads[i].name, threads[i].dest_name);
            } else if (b2) {
                threads[i].type = PRODUCER;
                threads[i].dest_buf = b2;
                strcpy(threads[i].name, threads[i].src_name);
            }
        }
    }
    
    int dl1_id = -1, dl2_id = -1;
    // EKLENDİ: Sadece test_deadlock bayrağı aktifse ve yeterli buffer varsa çalıştır
    if (num_buffers >= 2 && test_deadlock) {
        dl1_id = num_threads++;
        threads[dl1_id].id = dl1_id;
        strcpy(threads[dl1_id].name, "DL_Maker1");
        
        dl2_id = num_threads++;
        threads[dl2_id].id = dl2_id;
        strcpy(threads[dl2_id].name, "DL_Maker2");
        
        pthread_create(&threads[dl1_id].thread_id, NULL, deadlock_maker_1, &dl1_id);
        pthread_create(&threads[dl2_id].thread_id, NULL, deadlock_maker_2, &dl2_id);
    }
    
    pthread_t detector;
    pthread_create(&detector, NULL, deadlock_detector, NULL);
    
    for (int i = 0; i < num_threads; i++) {
        if (i == dl1_id || i == dl2_id) continue;
        
        if (threads[i].type == PRODUCER) {
            pthread_create(&threads[i].thread_id, NULL, producer_routine, &threads[i]);
        } else if (threads[i].type == CONSUMER) {
            pthread_create(&threads[i].thread_id, NULL, consumer_routine, &threads[i]);
        } else if (threads[i].type == TRANSFER) {
            pthread_create(&threads[i].thread_id, NULL, transfer_routine, &threads[i]);
        }
    }
    
    log_event("System started. Running for %d seconds...", runtime_seconds);
    msleep(runtime_seconds * 1000);
    
    system_running = false;
    log_event("System stopping...");
    
    for (int i = 0; i < num_buffers; i++) {
        for (int j = 0; j < num_threads; j++) {
            sem_post(&buffers[i].empty);
            sem_post(&buffers[i].full);
        }
    }
    
    printf("\n--- Performance Tracking ---\n");
    int total_processed = 0;
    for (int i = 0; i < num_threads; i++) {
        if (i == dl1_id || i == dl2_id) continue;
        printf("Thread %s:\n", threads[i].name);
        printf("  Items Processed: %d\n", threads[i].items_processed);
        if (threads[i].items_processed > 0) {
            printf("  Avg Wait Time on Semaphores: %.2f ms\n", threads[i].total_wait_time / threads[i].items_processed);
            printf("  Avg Block Time on Mutexes: %.2f ms\n", threads[i].total_block_time / threads[i].items_processed);
        }
        total_processed += threads[i].items_processed;
    }
    
    if (runtime_seconds > 0) {
        printf("\nTotal Throughput: %.2f items/sec\n", total_processed / (double)runtime_seconds);
        printf("Deadlock Frequency (alerts/sec): %.2f\n", deadlock_count / (double)runtime_seconds);
    }
    
    return 0;
}