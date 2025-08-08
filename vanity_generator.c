#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <sodium.h>
#include <sqlite3.h>
#include <stdatomic.h>
#include <unistd.h>

#define NUM_THREADS 8
#define BATCH_SIZE 1000

static const char* BASE58_ALPHABET = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
static const char* TARGETS[] = {"pump", "bonk", "bags", "jups", "moon"};
static const int NUM_TARGETS = 5;

atomic_uint_fast64_t total_generated = 0;
atomic_uint_fast64_t found_count = 0;
pthread_mutex_t db_mutex = PTHREAD_MUTEX_INITIALIZER;
sqlite3* db;
time_t start_time;

void base58_encode(const unsigned char* input, size_t input_len, char* output, size_t* output_len) {
    size_t zeros = 0;
    while (zeros < input_len && input[zeros] == 0) zeros++;
    
    size_t size = (input_len - zeros) * 138 / 100 + 1;
    unsigned char buffer[size];
    memset(buffer, 0, size);
    
    for (size_t i = zeros; i < input_len; i++) {
        unsigned int carry = input[i];
        for (size_t j = 0; j < size; j++) {
            carry += (unsigned int)buffer[j] << 8;
            buffer[j] = carry % 58;
            carry /= 58;
        }
    }
    
    size_t length = 0;
    for (size_t i = 0; i < size && buffer[size - 1 - i] == 0; i++);
    
    for (size_t i = 0; i < zeros; i++) {
        output[length++] = '1';
    }
    
    for (size_t i = size - 1; i < size; i--) {
        if (buffer[i] == 0 && i == size - 1) continue;
        output[length++] = BASE58_ALPHABET[buffer[i]];
        if (i == 0) break;
    }
    
    output[length] = '\0';
    *output_len = length;
}

int check_suffix(const char* address, size_t len, char* matched_suffix) {
    if (len < 4) return 0;
    
    for (int i = 0; i < NUM_TARGETS; i++) {
        if (memcmp(address + len - 4, TARGETS[i], 4) == 0) {
            strcpy(matched_suffix, TARGETS[i]);
            return 1;
        }
    }
    return 0;
}

void save_to_db(const char* suffix, const char* public_key, const char* private_key) {
    pthread_mutex_lock(&db_mutex);
    
    char* err_msg = 0;
    char sql[512];
    time_t now = time(NULL);
    
    snprintf(sql, sizeof(sql), 
        "INSERT INTO keypairs (suffix, public_key, private_key, timestamp) VALUES ('%s', '%s', '%s', %ld)",
        suffix, public_key, private_key, now);
    
    sqlite3_exec(db, sql, 0, 0, &err_msg);
    
    if (err_msg) {
        fprintf(stderr, "SQL error: %s\n", err_msg);
        sqlite3_free(err_msg);
    }
    
    pthread_mutex_unlock(&db_mutex);
}

void* worker_thread(void* arg) {
    int thread_id = *(int*)arg;
    unsigned char seed[32];
    unsigned char public_key[32];
    unsigned char private_key[64];
    char public_key_base58[64];
    char private_key_base58[128];
    char matched_suffix[5];
    size_t public_len, private_len;
    
    while (1) {
        for (int i = 0; i < BATCH_SIZE; i++) {
            randombytes_buf(seed, 32);
            crypto_sign_seed_keypair(public_key, private_key, seed);
            
            base58_encode(public_key, 32, public_key_base58, &public_len);
            
            if (check_suffix(public_key_base58, public_len, matched_suffix)) {
                base58_encode(private_key, 64, private_key_base58, &private_len);
                
                printf("[Thread %d] Found match! Suffix: %s, Public: %s\n", 
                    thread_id, matched_suffix, public_key_base58);
                
                save_to_db(matched_suffix, public_key_base58, private_key_base58);
                atomic_fetch_add(&found_count, 1);
            }
            
            uint64_t total = atomic_fetch_add(&total_generated, 1) + 1;
            
            if (total % 1000000 == 0) {
                time_t now = time(NULL);
                double elapsed = difftime(now, start_time);
                double rate = total / elapsed;
                printf("Generated: %lu | Found: %lu | Rate: %.0f keys/sec | ", 
                    total, atomic_load(&found_count), rate);
                
                if (total % 100000000 == 0) {
                    printf("100M milestone: %.2f seconds\n", elapsed);
                } else {
                    printf("\n");
                }
            }
        }
    }
    
    return NULL;
}

int main() {
    if (sodium_init() < 0) {
        fprintf(stderr, "Failed to initialize libsodium\n");
        return 1;
    }
    
    // Initialize SQLite
    int rc = sqlite3_open("vanity_keys.db", &db);
    if (rc) {
        fprintf(stderr, "Can't open database: %s\n", sqlite3_errmsg(db));
        return 1;
    }
    
    char* err_msg = 0;
    const char* create_table = "CREATE TABLE IF NOT EXISTS keypairs ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                              "suffix TEXT NOT NULL,"
                              "public_key TEXT NOT NULL,"
                              "private_key TEXT NOT NULL,"
                              "timestamp INTEGER NOT NULL);";
    
    rc = sqlite3_exec(db, create_table, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "SQL error: %s\n", err_msg);
        sqlite3_free(err_msg);
        return 1;
    }
    
    printf("Starting Solana vanity address generator with %d threads...\n", NUM_THREADS);
    start_time = time(NULL);
    
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, worker_thread, &thread_ids[i]);
    }
    
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    sqlite3_close(db);
    return 0;
}
