#include "utils.h"
#include <stdarg.h>
#include <ctype.h>

Buffer buffers[MAX_BUFFERS];
int num_buffers = 0;

ThreadData threads[MAX_THREADS];
int num_threads = 0;

int deadlock_count = 0;
bool system_running = true;
int runtime_seconds = 60; // Varsayılan çalışma süresi

pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

double get_time_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (ts.tv_sec * 1000.0) + (ts.tv_nsec / 1000000.0);
}

void msleep(int ms) {
    usleep(ms * 1000);
}

void log_event(const char *format, ...) {
    pthread_mutex_lock(&log_mutex);
    va_list args;
    va_start(args, format);
    double t = get_time_ms();
    printf("[%.2f] ", t);
    vprintf(format, args);
    printf("\n");
    va_end(args);
    pthread_mutex_unlock(&log_mutex);
}

Buffer *find_buffer(const char *name) {
    for (int i = 0; i < num_buffers; i++) {
        if (strcmp(buffers[i].name, name) == 0) {
            return &buffers[i];
        }
    }
    return NULL;
}

// Yardımcı fonksiyon: Mutex pointerından buffer ismini bulmak için
const char* get_lock_name(pthread_mutex_t *m) {
    for (int i = 0; i < num_buffers; i++) {
        if (&buffers[i].mutex == m) {
            return buffers[i].name;
        }
    }
    return "Unknown Lock";
}

// Deadlock state
typedef struct {
    pthread_mutex_t *waiting_for;
    pthread_mutex_t *holding[MAX_HELD_LOCKS];
    int num_held;
} LockGraphState;

LockGraphState lock_graph[MAX_THREADS];
pthread_mutex_t graph_mutex = PTHREAD_MUTEX_INITIALIZER;

void my_mutex_lock(int thread_id, pthread_mutex_t *m) {
    double start = get_time_ms();
    
    pthread_mutex_lock(&graph_mutex);
    lock_graph[thread_id].waiting_for = m;
    pthread_mutex_unlock(&graph_mutex);
    
    pthread_mutex_lock(m);
    
    pthread_mutex_lock(&graph_mutex);
    lock_graph[thread_id].waiting_for = NULL;
    if (lock_graph[thread_id].num_held < MAX_HELD_LOCKS) {
        lock_graph[thread_id].holding[lock_graph[thread_id].num_held++] = m;
    }
    pthread_mutex_unlock(&graph_mutex);
    
    double end = get_time_ms();
    threads[thread_id].total_block_time += (end - start);
    
    // EKLENDİ: Lock alınma logu
    log_event("Thread %s has Lock %s", threads[thread_id].name, get_lock_name(m));
}

void my_mutex_unlock(int thread_id, pthread_mutex_t *m) {
    pthread_mutex_lock(&graph_mutex);
    for (int i = 0; i < lock_graph[thread_id].num_held; i++) {
        if (lock_graph[thread_id].holding[i] == m) {
            lock_graph[thread_id].holding[i] = lock_graph[thread_id].holding[--lock_graph[thread_id].num_held];
            break;
        }
    }
    pthread_mutex_unlock(&graph_mutex);
    
    pthread_mutex_unlock(m);
    
    // EKLENDİ: Lock bırakılma logu
    log_event("Thread %s released Lock %s", threads[thread_id].name, get_lock_name(m));
}

void parse_config(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) {
        perror("fopen config");
        exit(1);
    }
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        line[strcspn(line, "\r")] = 0;
        
        // EKLENDİ: $ işaretlerini satırdan tamamen temizle
        int j = 0;
        for (int i = 0; line[i]; i++) {
            if (line[i] != '$') {
                line[j++] = line[i];
            }
        }
        line[j] = '\0';
        
        if (strlen(line) == 0) continue;
        
        // EKLENDİ: t:XX satırını algıla ve süreyi dinamik ayarla
        if (strncmp(line, "t:", 2) == 0) {
            runtime_seconds = atoi(line + 2);
            continue;
        }
        
        if (strncmp(line, "Buffer", 6) == 0 || strncmp(line, "BUFFER", 6) == 0) {
            char name[MAX_NAME_LEN];
            int size;
            if (sscanf(line, "%*s %[^[][%d]", name, &size) == 2) {
                strcpy(buffers[num_buffers].name, name);
                buffers[num_buffers].size = size;
                buffers[num_buffers].data = malloc(sizeof(int) * size);
                buffers[num_buffers].head = 0;
                buffers[num_buffers].tail = 0;
                buffers[num_buffers].count = 0;
                pthread_mutex_init(&buffers[num_buffers].mutex, NULL);
                sem_init(&buffers[num_buffers].empty, 0, size);
                sem_init(&buffers[num_buffers].full, 0, 0);
                num_buffers++;
            }
        } else {
            char *gt1 = strchr(line, '>');
            char *gt2 = gt1 ? strchr(gt1 + 1, '>') : NULL;
            
            if (gt1 && gt2) {
                // B>C3>A 200
                *gt1 = 0;
                *gt2 = 0;
                char *space = strchr(gt2 + 1, ' ');
                if (space) *space = 0;
                
                ThreadData *t = &threads[num_threads];
                t->id = num_threads;
                strcpy(t->src_name, line);
                strcpy(t->name, gt1 + 1);
                strcpy(t->dest_name, gt2 + 1);
                t->wait_time_ms = space ? atoi(space + 1) : 100;
                t->type = TRANSFER;
                t->items_processed = 0;
                t->total_wait_time = 0;
                t->total_block_time = 0;
                num_threads++;
            } else if (gt1) {
                // P1>A 100
                *gt1 = 0;
                char *space = strchr(gt1 + 1, ' ');
                if (space) *space = 0;
                
                ThreadData *t = &threads[num_threads];
                t->id = num_threads;
                strcpy(t->src_name, line);
                strcpy(t->dest_name, gt1 + 1);
                t->wait_time_ms = space ? atoi(space + 1) : 100;
                t->type = CONSUMER; // default, will resolve in init_system
                t->items_processed = 0;
                t->total_wait_time = 0;
                t->total_block_time = 0;
                num_threads++;
            }
        }
    }
    fclose(f);
}

bool check_cycle(int thread_id, bool *visited, bool *rec_stack) {
    if (visited[thread_id] == false) {
        visited[thread_id] = true;
        rec_stack[thread_id] = true;
        
        pthread_mutex_lock(&graph_mutex);
        pthread_mutex_t *waiting_for = lock_graph[thread_id].waiting_for;
        int next_thread = -1;
        if (waiting_for != NULL) {
            for (int i = 0; i < num_threads; i++) {
                for (int j = 0; j < lock_graph[i].num_held; j++) {
                    if (lock_graph[i].holding[j] == waiting_for) {
                        next_thread = i;
                        break;
                    }
                }
                if (next_thread != -1) break;
            }
        }
        pthread_mutex_unlock(&graph_mutex);
        
        if (next_thread != -1) {
            if (!visited[next_thread] && check_cycle(next_thread, visited, rec_stack)) {
                return true;
            } else if (rec_stack[next_thread]) {
                return true;
            }
        }
    }
    rec_stack[thread_id] = false;
    return false;
}

void *deadlock_detector(void *arg) {
    while (system_running) {
        msleep(1000); // Check every second
        
        bool visited[MAX_THREADS] = {false};
        bool rec_stack[MAX_THREADS] = {false};
        bool deadlock_found = false;
        
        for (int i = 0; i < num_threads; i++) {
            if (!visited[i]) {
                if (check_cycle(i, visited, rec_stack)) {
                    deadlock_found = true;
                    break;
                }
            }
        }
        
        if (deadlock_found) {
            log_event("CRITICAL: Deadlock detected in resource allocation graph!");
            deadlock_count++;
        }
    }
    return NULL;
}