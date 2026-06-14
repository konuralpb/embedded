typedef enum {
    RELAY_CH_1 = 0,
    RELAY_CH_2,
    RELAY_CH_3,
    RELAY_CH_4,
    RELAY_CH_5,
    RELAY_CH_6,
    RELAY_CH_7,
    RELAY_CH_8,
    RELAY_CH_MAX
} relay_channel_t;

void relay_init();
void relay_set(relay_channel_t relay, char status);
void relay_feedback(relay_channel_t relay);
void relay_check();
void relay_feedback_task();