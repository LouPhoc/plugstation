#pragma once

ENTER_NAMESPACE(SEX)
struct Device;
struct Feature;
struct Output;
struct Sink;
struct Output_ID;
enum Notification : int;

struct Client
{
    CURLM *multi;
    CURL *easy;
    const char *server;
    uint32_t connectionid;
    uint32_t connectioncounter;
    int netstatus;
    int sistatus;
    uint32_t msgidcounter;
    Optional<bool> scan_activate;
    uint32_t scan_ack_wait_id;
    char *accum;
    size_t acccap;
    size_t accsize;
    uint32_t maxpingtime;
    SDL_TimerID pingtimer;
    SDL_TimerID wspingtimer;

    Device *devices;
    Feature *features;
    Output *outputs;
    size_t num_devices;
    size_t num_features;
    size_t num_outputs;

    Sink **sinks;
    size_t num_sinks;
    size_t cap_sinks;

    void *calldata;
    void (*notified)(Notification notification, void *calldata);

    void destroy();
    bool perform();
    bool connect(const char *server);
    void disconnect();
    bool net_ok();
    void scan(bool activate);
    Sink *new_sink();
    void free_sink(Sink *sink);
    void set_sink_output(Sink *sink, Output *out);
    Output *find_output(const Output_ID &id);
    Output *find_best_effort_output(const Output_ID &id);
};

enum Notification : int
{
    NEW_CONNECTION,
    OK_CONNECTION,
    FAILED_CONNECTION,
    DEVICE_GONE,
    DEVICE_LIST_CHANGED,
};

struct Device
{
    uint32_t id;
    const char *name;
    const char *display_name;
    Feature *features;
    size_t num_features;
    Output *outputs;
    size_t num_outputs;
};

struct Feature
{
    uint32_t id;
    const char *description;
    Device *device;
    Output *outputs;
    size_t num_outputs;
};

struct Output
{
    uint32_t id;
    const char *type;
    const char *display_text;
    int32_t value[2];
    Feature *feature;
    Output_ID make_id(const char *server, uint32_t connection);
    int32_t value_from_normalized(double x);
};

struct Output_ID
{
    const char *server;
    uint32_t connection;
    uint32_t device, feature, output;
    const char *device_name, *feature_desc, *output_type; // for persistence
    bool equals(const Output_ID &other);
};

enum Sink_Status : int
{
    VALUE_MUST_SEND = 1 << 0,
    VALUE_ACK_WAIT = 1 << 1,
};

struct Sink
{
    Client *client;
    size_t index;
    Output_ID id;
    float value;
    int status;
    uint32_t ack_id;
    void write(float value);
};

Client *new_client();

LEAVE_NAMESPACE(SEX)
