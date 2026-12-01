#include <stdio.h>
#include <time.h>
#include <mosquitto.h>
#include <cjson/cJSON.h>

void on_message(struct mosquitto *mosq, void *obj, const struct mosquitto_message *msg) {
    (void)mosq;
    (void)obj;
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
    printf("Temperature: %.2f°C\nHumidity: %.2f%%\nBattery: %d%%\n", temperature->valuedouble, humidity->valuedouble, battery->valueint);

    printf("\n");
    cJSON_Delete(json);
}

int main(void) {
    mosquitto_lib_init();

    struct mosquitto *mosq = mosquitto_new(NULL, true, NULL);
    if(mosq == NULL ){
        printf("Failed to create mosquitto instance\n");
        return 1;
    }


    int rc = mosquitto_connect(mosq, "localhost", 1883, 60);
    if(rc==MOSQ_ERR_SUCCESS){
        printf("Connected to MQTT broker\n");
    } else {
        printf("Failed to connect to MQTT broker\n");
    }

    mosquitto_subscribe(mosq, NULL, "iot/devices/+/telemetry", 0);

    mosquitto_message_callback_set(mosq, on_message);
    mosquitto_loop_start(mosq);

    printf("Press Enter to exit...\n");
    getchar();

    mosquitto_disconnect(mosq);
    mosquitto_loop_stop(mosq, false);
    mosquitto_destroy(mosq);
    mosquitto_lib_cleanup();

    return 0;
}