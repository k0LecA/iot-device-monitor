#include <stdio.h>
#include <time.h>
#include <mosquitto.h>
#include <cjson/cJSON.h>
#include <string.h> //strlen
#include <stdlib.h>
#include <getopt.h>
#include <signal.h>
#include <pthread.h>

void on_connect(struct mosquitto *mosq, void *obj, int rc) {
    (void)obj;

    if (rc != 0) {
        fprintf(stderr, "Connection failed: %s\n", mosquitto_connack_string(rc));
        return;
    }

    printf("Connected to MQTT broker\n");

    rc = mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 0);

    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "Subscription failed: %s\n", mosquitto_strerror(rc));
    }
}

void on_disconnect(struct mosquitto *mosq, void *obj, int rc) {
    (void)mosq;
    (void)obj;

    if (rc != 0) {
        fprintf(stderr, "Connection lost: %s\n", mosquitto_strerror(rc));
        printf("Waiting for automatic reconnection...\n");
    } else {
        printf("Disconnected normally\n");
    }
}

void on_subscribe(struct mosquitto *mosq, void *obj, int mid, int qos_count, const int *granted_qos) {
    (void)mosq;
    (void)obj;
    (void)mid;

    for (int i = 0; i < qos_count; i++) {
        if (granted_qos[0] == 128) {
            printf("Subscription rejected\n");
        } else {
            printf("Subscribed with QoS %d\n", granted_qos[0]);
        }
    }
}

void publish_alert(struct mosquitto *mosq,
                   const char *device_id,
                   const char *alert_type,
                   double value,
                   double timestamp) {
    cJSON *json = cJSON_CreateObject();

    cJSON_AddStringToObject(json, "device_id", device_id);
    cJSON_AddStringToObject(json, "alert", alert_type);
    cJSON_AddNumberToObject(json, "value", value);
    cJSON_AddNumberToObject(json, "timestamp", timestamp);

    char *json_str = cJSON_PrintUnformatted(json);

    char topic[256];
    snprintf(topic, sizeof(topic), "iot/devices/%s/alert", device_id);

    mosquitto_publish(mosq, NULL, topic, strlen(json_str), json_str, 0, false);

    cJSON_free(json_str);
    cJSON_Delete(json);
}

void on_message(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg) {
    FILE *file = obj;

    //(void)mosq;
    //(void)obj;
    //printf("Topic: %s\n", msg->topic);
    //printf("Message: %.*s\n", msg->payloadlen, (char *)msg->payload);
    cJSON *json = cJSON_ParseWithLength(msg->payload, msg->payloadlen);
    if (json == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            printf("Error: %s\n", error_ptr);
        }
        cJSON_Delete(json);
    }
    //printf("Received JSON message:\n%s\n", cJSON_Print(json));
    cJSON *device_id = cJSON_GetObjectItemCaseSensitive(json, "device_id");
    cJSON *temperature = cJSON_GetObjectItemCaseSensitive(json, "temperature");
    cJSON *humidity = cJSON_GetObjectItemCaseSensitive(json, "humidity");
    cJSON *battery = cJSON_GetObjectItemCaseSensitive(json, "battery");
    cJSON *timestamp = cJSON_GetObjectItemCaseSensitive(json, "timestamp");

    time_t rawtime = (time_t)timestamp->valuedouble;
    struct tm *timeinfo = localtime(&rawtime);
    char time_str[20];
    strftime(time_str, sizeof(time_str), "%H:%M:%S", timeinfo);

    if(!cJSON_IsString(device_id) && (device_id->valuestring == NULL) &&
       !cJSON_IsNumber(temperature) &&
       !cJSON_IsNumber(humidity) &&
       !cJSON_IsNumber(battery) &&
       !cJSON_IsNumber(timestamp)) {
            printf("Invalid JSON message received\n");
            cJSON_Delete(json);
            return;
    }

    printf("[%s] Device: %s\n", time_str, device_id->valuestring);
    printf("%-13s %.2f°C\n", "Temperature:", temperature->valuedouble);
    printf("%-13s %.2f%%\n", "Humidity:", humidity->valuedouble);
    printf("%-13s %d%%\n", "Battery:", battery->valueint);  
    
    if (file != NULL) {
        fprintf(file,"[%s] Device: %s\n", time_str, device_id->valuestring);
        fprintf(file,"%-13s %.2f°C\n", "Temperature:", temperature->valuedouble);
        fprintf(file,"%-13s %.2f%%\n", "Humidity:", humidity->valuedouble);
        fprintf(file,"%-13s %d%%\n", "Battery:", battery->valueint);  
        fflush(file);
    }

    if(temperature->valuedouble > 30.0) {
        printf("Warning: High temperature detected!\n");
        publish_alert(mosq,device_id->valuestring,"HIGH_TEMP",temperature->valuedouble,timestamp->valuedouble);
    }
    if(humidity->valuedouble > 80.0) {
        printf("Warning: High humidity detected!\n");
    }
    if(battery->valueint < 20) {
        printf("Warning: Low battery level detected!\n");
    }
    printf("\n");

    cJSON_Delete(json);
}


int main(int argc, char *argv[]) {
    sigset_t signals;

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);

    if (pthread_sigmask(SIG_BLOCK, &signals, NULL) != 0) {
        fprintf(stderr, "Failed to configure signal handling\n");
        return 1;
    }
    const char *host = "localhost";
    int port=1883;
    const char *outfile = NULL;
    FILE *file = NULL;
    int opt;
    while ((opt = getopt(argc, argv, "H:P:o:h")) != -1) {
        switch (opt) {
            case 'H':
                host = optarg;
                break;
            case 'P':
                port = atoi(optarg);
                break;
            case 'o':
                outfile = optarg;
                break;
            case 'h':
                printf("Usage: %s [options]\n", argv[0]);
                printf("  -H <host>  MQTT broker address\n");
                printf("  -h         Display help\n");
                printf("  -o <file>  Enable logging to an output file\n");
                return 0;
            default:
                return 1;
        }
    }

    if (outfile != NULL) {
        file = fopen(outfile, "a");

        if (file == NULL) {
            perror("Failed to open output file");
            return 1;
        }
    }

    mosquitto_lib_init();

    struct mosquitto *mosq = mosquitto_new(NULL, true, file);

    if (mosq == NULL) {
        fprintf(stderr, "Failed to create mosquitto\n");
        if (file != NULL) {
            fclose(file);
        }
        mosquitto_lib_cleanup();
        return 1;
    }

    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_disconnect_callback_set(mosq, on_disconnect);
    mosquitto_subscribe_callback_set(mosq, on_subscribe);
    mosquitto_message_callback_set(mosq, on_message);

    mosquitto_reconnect_delay_set(mosq, 1, 30, true);

    int rc = mosquitto_connect_async(mosq, host, port, 60);

    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "Connection setup failed: %s\n", mosquitto_strerror(rc));
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        if (file != NULL) {
            fclose(file);
        }
        return 1;
    }

    rc = mosquitto_loop_start(mosq);

    if (rc != MOSQ_ERR_SUCCESS) {
        fprintf(stderr, "Network loop failed: %s\n", mosquitto_strerror(rc));
        if (file != NULL) {
            fclose(file);
        }
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        return 1;
    }

    printf("Press Ctrl+C to exit...\n");

    int sig;
    int signal_rc = sigwait(&signals, &sig);

    printf("\nShutting down...\n");

    mosquitto_disconnect(mosq);
    mosquitto_loop_stop(mosq, false);
    mosquitto_destroy(mosq);
    mosquitto_lib_cleanup();

    if (file != NULL) {
        fclose(file);
    }

    printf("Shutdown complete\n");

    return signal_rc == 0 ? 0 : 1;
}