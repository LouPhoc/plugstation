#include "dgs_sex.h"
#include "dgs_utility.h"
#include "dgs_config.h"
#include <SDL3/SDL.h>
#include <curl/curl.h>
#include <jansson.h>

#define DGS_PROTOCOL_MAJOR 4
#define DGS_PROTOCOL_MINOR 0

ENTER_NAMESPACE(SEXI)
using namespace SEX;

enum Net_Status
{
    NET_NULL = 0,
    NET_HANDSHAKE,
    NET_OK,
    NET_FAIL,
};

enum Server_Info_Status
{
    SI_NULL = 0,
    SI_REQUESTED = 1,
    SI_OBTAINED = 2,
};

uint32_t next_msgid(uint32_t *counter);
json_t *simple_json_message(const char *type, json_t **pdict, uint32_t *counter);

void clear_devices(Client *client);
void display_devices(Client *client, FILE *stream = stderr);

void on_receive_message(Client *client, const char *type, json_t *msg);
void on_receive_devices(Client *client, json_t *jdevs);
void on_receive_bundle(Client *client, json_t *bundle);

void client_send_values(Client *client);
void client_send_scan_request(Client *client);
void client_ack_message_id(Client *client, uint32_t ack_id);
void client_connection_fail(Client *client);

bool client_websocket_send(Client *client, json_t *jmsg);
bool client_websocket_send_ping(Client *client);
bool client_websocket_send_close(Client *client);
bool client_websocket_send_generic(Client *client, const char *text, size_t size, int what);
bool client_websocket_receive(Client *client);

LEAVE_NAMESPACE(SEXI)

SEX::Client *SEX::new_client()
{
    Client *client;
    CURLM *multi;

    multi = curl_multi_init();
    if (!multi)
        return NULL;

    client = NEW(Client);
    client->multi = multi;
    client->acccap = 8192;
    client->accum = (char *)malloc(client->acccap);
    return client;
}

void SEX::Client::destroy()
{
    this->disconnect();
    free(this->sinks);
    free(this->accum);
    curl_multi_cleanup(this->multi);
    free(this);
}

bool SEX::Client::perform()
{
    CURLMcode mc;
    CURLcode cc;
    CURLMsg *msg;
    int running = 0;
    int remaining = 0;

    if (this->netstatus == SEXI::NET_NULL || this->netstatus == SEXI::NET_FAIL)
        return false;

    mc = curl_multi_perform(this->multi, &running);
    if (mc != CURLM_OK)
        return false;

    if (this->netstatus == SEXI::NET_HANDSHAKE)
    {
        while ((msg = curl_multi_info_read(multi, &remaining)))
        {
            if (msg->msg == CURLMSG_DONE)
            {
                cc = msg->data.result;
                if (cc != CURLE_OK)
                    SEXI::client_connection_fail(this);
                else
                {
                    this->netstatus = SEXI::NET_OK;
                    if (this->notified)
                        this->notified(OK_CONNECTION, this->calldata);
                }
            }
        }
    }

    if (this->netstatus == SEXI::NET_OK && this->sistatus == SEXI::SI_NULL)
    {
        json_t *dict;
        json_t *jmsg = SEXI::simple_json_message("RequestServerInfo", &dict, &this->msgidcounter);
        json_object_set_new(dict, "ClientName", json_string(PROJECT_DISPLAY_NAME));
        json_object_set_new(dict, "ProtocolVersionMajor", json_integer(DGS_PROTOCOL_MAJOR));
        json_object_set_new(dict, "ProtocolVersionMinor", json_integer(DGS_PROTOCOL_MINOR));
        if (SEXI::client_websocket_send(this, jmsg))
            this->sistatus = SEXI::SI_REQUESTED;
        json_decref(jmsg);
    }

    if (this->netstatus == SEXI::NET_OK && this->sistatus != SEXI::SI_NULL)
    {
        SEXI::client_send_values(this);
        SEXI::client_send_scan_request(this);

        while (SEXI::client_websocket_receive(this))
        {
            json_t *jbundle = json_loadb(this->accum, this->accsize, 0, NULL);
            if (!jbundle)
            {
                /* ERROR */
                SEXI::client_websocket_send_close(this);
                SEXI::client_connection_fail(this);
            }
            else
            {
                SEXI::on_receive_bundle(this, jbundle);
                json_decref(jbundle);
            }
        }

    }

    return true;
}

bool SEX::Client::connect(const char *server)
{
    CURLMcode mc;
    CURLcode cc;
    CURL *easy;
    uint32_t connectionid;

    this->disconnect();

    do
    {
        connectionid = this->connectioncounter++;
    } while (connectionid == 0);
    this->connectionid = connectionid;

    if (this->notified)
        this->notified(NEW_CONNECTION, this->calldata);

    if (strncmp(server, "ws:", 3) != 0 ||
        !(easy = curl_easy_init()))
    {
        SEXI::client_connection_fail(this);
        return false;
    }

    if ((cc = curl_easy_setopt(easy, CURLOPT_URL, server)) != CURLE_OK ||
        (cc = curl_easy_setopt(easy, CURLOPT_CONNECT_ONLY, 2L)) != CURLE_OK ||
        (mc = curl_multi_add_handle(this->multi, easy)) != CURLM_OK)
    {
        SEXI::client_connection_fail(this);
        curl_easy_cleanup(easy);
        return false;
    }

    this->easy = easy;
    this->server = DGS::string(server);
    this->netstatus = SEXI::NET_HANDSHAKE;
    this->sistatus = SEXI::SI_NULL;
    this->msgidcounter = 1;
    this->accsize = 0;
    this->pingtimer = 0;

    this->wspingtimer = SDL_AddTimer(
        20000,
        [](void *userdata, SDL_TimerID, Uint32 interval) -> uint32_t
        {
            SDL_RunOnMainThread(
                [](void *userdata)
                {
                    Client *client = (Client *)userdata;
                    SEXI::client_websocket_send_ping(client);
                },
                userdata, true);
            return interval;
        },
        this);

    return true;
}

void SEX::Client::disconnect()
{
    size_t i;

    SEXI::clear_devices(this);

    if (this->pingtimer)
    {
        SDL_RemoveTimer(this->pingtimer);
        this->pingtimer = 0;
    }

    if (this->wspingtimer)
    {
        SDL_RemoveTimer(this->wspingtimer);
        this->wspingtimer = 0;
    }

    if (this->easy)
    {
        curl_multi_remove_handle(this->multi, this->easy);
        curl_easy_cleanup(this->easy);
        this->easy = NULL;
    }

    for (i = 0; i < this->num_sinks; ++i)
    {
        Sink *sink = this->sinks[i];
        sink->status = 0;
        sink->id.connection = 0;
    }

    this->server = NULL;
    this->connectionid = 0;
    this->netstatus = SEXI::NET_NULL;
    this->scan_activate.valid = false;
    this->scan_ack_wait_id = 0;
}

bool SEX::Client::net_ok()
{
    return this->netstatus == SEXI::NET_OK;
}

void SEX::Client::scan(bool activate)
{
    this->scan_activate.valid = true;
    this->scan_activate.value = activate;
}

SEX::Sink *SEX::Client::new_sink()
{
    Sink *sink;

    if (this->num_sinks == this->cap_sinks)
    {
        this->cap_sinks += 32;
        this->sinks = RENEW_ARRAY(Sink *, this->sinks, this->cap_sinks);
    }

    sink = NEW(Sink);
    sink->client = this;
    sink->index = this->num_sinks;

    this->sinks[this->num_sinks] = sink;
    this->num_sinks += 1;

    return sink;
}

void SEX::Client::free_sink(Sink *sink)
{
    size_t num = this->num_sinks;
    size_t srci;
    size_t dsti;

    if (!sink)
        return;

    assert(sink->index < num);
    assert(this->sinks[sink->index] == sink);

    for (srci = 0, dsti = 0; srci < num; ++srci)
    {
        Sink *current = this->sinks[srci];
        if (current != sink)
        {
            current->index = dsti;
            this->sinks[dsti++] = current;
        }
    }

    this->num_sinks = dsti;
    assert(srci == dsti + 1);

    free(sink);
}

void SEX::Client::set_sink_output(Sink *sink, Output *out)
{
    Output_ID old_id = sink->id;
    Output_ID new_id = {};

    if (out)
        new_id = out->make_id(this->server, this->connectionid);
    if (old_id.equals(new_id))
        return;

    sink->id = new_id;
    sink->value = 0;
    sink->status = 0;
}

SEX::Output *SEX::Client::find_output(const Output_ID &id)
{
    size_t i;
    size_t n = this->num_outputs;

    if (!this->server || this->server != id.server ||
        this->connectionid != id.connection)
    {
        return NULL;
    }

    for (i = 0; i < n; ++i)
    {
        Output *out = &this->outputs[i];
        Feature *feat = out->feature;
        Device *dev = feat->device;
        if (id.output == out->id &&
            id.feature == feat->id &&
            id.device == dev->id)
        {
            return out;
        }
    }

    return NULL;
}

SEX::Output *SEX::Client::find_best_effort_output(const Output_ID &id)
{
    SEX::Output *out;
    size_t i;

    {
        Output_ID id2 = id;
        id2.server = this->server;
        id2.connection = this->connectionid;
        out = find_output(id2);
    }

    if (out && out->type == id.output_type &&
        out->feature->description == id.feature_desc &&
        out->feature->device->name == id.device_name)
    {
        return out;
    }

    out = NULL;
    for (i = 0; !out && i < this->num_outputs; ++i)
    {
        SEX::Output *current = &this->outputs[i];
        if (current->type == id.output_type &&
            current->feature->description == id.feature_desc &&
            current->feature->device->name == id.device_name)
        {
            out = current;
        }
    }

    return out;
}

void SEX::Sink::write(float value)
{
    this->value = value;
    this->status |= VALUE_MUST_SEND;
}

void SEXI::on_receive_message(Client *client, const char *type, json_t *msg)
{
    json_int_t id = 0;
    bool idvalid = false;
    json_t *j;

    j = json_object_get(msg, "Id");
    if (j && json_is_integer(j))
    {
        id = json_integer_value(j);
        if (id >= 0 && id <= UINT32_MAX)
            idvalid = true;
    }

    if (0)
    {
        fprintf(
            stderr, "Received \"%s\" Id:%lld Valid:%s\n",
            type, (long long)id, idvalid ? "yes" : "no");
    }

    if (!idvalid)
        return;

    /* */

    if (!strcmp(type, "ServerInfo"))
    {
        json_t *obj;
        json_int_t maxpingtime;

        TRACE("Receive server info");

        if (!(obj = json_object_get(msg, "ProtocolVersionMajor")) ||
            !json_is_integer(obj) || json_integer_value(obj) != DGS_PROTOCOL_MAJOR ||
            !(obj = json_object_get(msg, "ProtocolVersionMinor")) ||
            !json_is_integer(obj) || json_integer_value(obj) != DGS_PROTOCOL_MINOR ||
            !(obj = json_object_get(msg, "MaxPingTime")) ||
            !json_is_integer(obj) || (maxpingtime = json_integer_value(obj)) < 0 || maxpingtime > UINT32_MAX)
        {
            /* ERROR */
            SEXI::client_websocket_send_close(client);
            SEXI::client_connection_fail(client);
            return;
        }

        client->maxpingtime = (uint32_t)maxpingtime;

        if (client->pingtimer)
        {
            SDL_RemoveTimer(client->pingtimer);
            client->pingtimer = 0;
        }

        if (client->maxpingtime > 0)
        {
            client->pingtimer = SDL_AddTimer(
                (uint32_t)(maxpingtime + 1) / 2,
                [](void *userdata, SDL_TimerID, Uint32 interval) -> uint32_t
                {
                    SDL_RunOnMainThread(
                        [](void *userdata)
                        {
                            Client *client = (Client *)userdata;
                            json_t *msg;
                            if (client->netstatus == NET_OK)
                            {
                                msg = SEXI::simple_json_message("Ping", NULL, &client->msgidcounter);
                                SEXI::client_websocket_send(client, msg);
                                json_decref(msg);
                            }
                        },
                        userdata, true);
                    return interval;
                },
                client);
        }

        client->sistatus = SI_OBTAINED;

        if (client->netstatus != NET_FAIL)
        {
            json_t *req = SEXI::simple_json_message("RequestDeviceList", NULL, &client->msgidcounter);
            SEXI::client_websocket_send(client, req);
            json_decref(req);
        }
    }
    else if (!strcmp(type, "DeviceList"))
    {
        json_t *jdevs;
        size_t i;

        TRACE("Receive device list");

        jdevs = json_object_get(msg, "Devices");
        SEXI::on_receive_devices(client, jdevs);

        if (0)
            SEXI::display_devices(client);

        /* */

        for (i = 0; i < client->num_sinks; ++i)
        {
            Sink *sink = client->sinks[i];
            Output_ID *id = &sink->id;
            SEX::Output *out;

            if (id->server != client->server)
            {
                continue; /* not for this server */
            }

            out = client->find_output(*id);
            if (out && out->type == id->output_type &&
                out->feature->description == id->feature_desc &&
                out->feature->device->name == id->device_name )
            {
                continue; /* device unchanged */
            }

            if (id->connection == client->connectionid)
            {
                /* device gone */
                id->connection = 0; /* NOTE if our output is missing from
                    the new device list, it ceases to map to this index
                    in the scope of this connection */
                if (client->notified)
                    client->notified(DEVICE_GONE, client->calldata);
            }
            else
            {
                out = client->find_best_effort_output(*id);
                if (out)
                {
                    *id = out->make_id(client->server, client->connectionid);
                    sink->value = 0;
                    sink->status = 0;
                }
            }
        }

        /* */

        if (client->netstatus != NET_FAIL)
        {
            if (client->notified)
                client->notified(DEVICE_LIST_CHANGED, client->calldata);
        }
    }
    else
    {
        /* ? */
    }

    /* */

    if (client->netstatus != NET_FAIL)
        client_ack_message_id(client, id);
}

void SEXI::clear_devices(Client *client)
{
    free(client->devices);
    free(client->features);
    free(client->outputs);
    client->devices = NULL;
    client->features = NULL;
    client->outputs = NULL;
    client->num_devices = 0;
    client->num_features = 0;
    client->num_outputs = 0;
}

void SEXI::display_devices(Client *client, FILE *stream)
{
    size_t i;
    fprintf(stream, "Devices:\n{\n");
    for (i = 0; i < client->num_devices; ++i)
    {
        Device *dev = &client->devices[i];
        fprintf(stream, "\t[%u] \"%s\"\n", dev->id, dev->name);
    }
    fprintf(stream, "}\nFeatures:\n{\n");
    for (i = 0; i < client->num_features; ++i)
    {
        Feature *feat = &client->features[i];
        Device *dev = feat->device;
        fprintf(stream, "\t[%u:%u] \"%s\"\n", dev->id, feat->id, feat->description);
    }
    fprintf(stream, "}\nOutputs:\n{\n");
    for (i = 0; i < client->num_outputs; ++i)
    {
        Output *out = &client->outputs[i];
        Feature *feat = out->feature;
        Device *dev = feat->device;
        fprintf(stream, "\t[%u:%u:%u] \"%s\" [%d;%d]\n", dev->id, feat->id, out->id, out->type, out->value[0], out->value[1]);
    }
    fprintf(stream, "}\n");
}

void SEXI::on_receive_devices(Client *client, json_t *jdevlist)
{
    int nthpass;
    size_t num_devs = 0;
    size_t num_feats = 0;
    size_t num_outs = 0;
    Device *cur_dev = NULL;
    Feature *cur_feat = NULL;
    Output *cur_out = NULL;

    if (!jdevlist || !json_is_object(jdevlist)) failed:
    {
        /* ERROR */
        clear_devices(client);
        client_websocket_send_close(client);
        client_connection_fail(client);
        return;
    }

    clear_devices(client);

    for (nthpass = 0; nthpass < 2; ++nthpass)
    {
        void *iter_dev;

        if (nthpass)
        {
            cur_dev = client->devices = NEW_ARRAY(Device, num_devs);
            cur_feat = client->features = NEW_ARRAY(Feature, num_feats);
            cur_out = client->outputs = NEW_ARRAY(Output, num_outs);
            client->num_devices = num_devs;
            client->num_features = num_feats;
            client->num_outputs = num_outs;
        }

        for (iter_dev = json_object_iter(jdevlist); iter_dev;
             iter_dev = json_object_iter_next(jdevlist, iter_dev))
        {
            json_t *jdev = json_object_iter_value(iter_dev);
            json_t *jfeatlist;
            void *iter_feat;

            if (!json_is_object(jdev) ||
                !(jfeatlist = json_object_get(jdev, "DeviceFeatures")) ||
                !json_is_object(jfeatlist))
                goto failed;

            if (!nthpass)
                ++num_devs;
            else
            {
                json_t *j;
                json_int_t id;

                if (!(j = json_object_get(jdev, "DeviceIndex")) ||
                      !json_is_integer(j) ||
                      (id = json_integer_value(j)) < 0 || id > UINT32_MAX)
                    goto failed;
                cur_dev->id = (uint32_t)id;

                if (!(j = json_object_get(jdev, "DeviceName")) ||
                    !json_is_string(j))
                    goto failed;
                cur_dev->name = DGS::string(json_string_value(j));

                j = json_object_get(jdev, "DeviceDisplayName");
                if (!j)
                    cur_dev->display_name = cur_dev->name;
                else
                {
                    if (!json_is_string(j))
                        goto failed;
                    cur_dev->display_name = DGS::string(json_string_value(j));
                }

                cur_dev->features = cur_feat;
                cur_dev->num_features = 0;
                cur_dev->outputs = cur_out;
                cur_dev->num_outputs = 0;
            }

            for (iter_feat = json_object_iter(jfeatlist); iter_feat;
                 iter_feat = json_object_iter_next(jfeatlist, iter_feat))
            {
                json_t *jfeat = json_object_iter_value(iter_feat);
                json_t *joutlist;
                void *iter_out;

                if (!json_is_object(jfeat))
                    goto failed;

                if (!nthpass)
                    ++num_feats;
                else
                {
                    json_t *j;
                    json_int_t id;

                    if (!(j = json_object_get(jfeat, "FeatureIndex")) ||
                        !json_is_integer(j) ||
                        (id = json_integer_value(j)) < 0 || id > UINT32_MAX)
                        goto failed;
                    cur_feat->id = (uint32_t)id;

                    if (!(j = json_object_get(jfeat, "FeatureDescription")) ||
                        !json_is_string(j))
                        goto failed;
                    cur_feat->description = DGS::string(json_string_value(j));

                    cur_feat->device = cur_dev;
                    cur_feat->outputs = cur_out;
                    cur_feat->num_outputs = 0;
                    cur_dev->num_features += 1;
                }

                joutlist = json_object_get(jfeat, "Output");
                if (joutlist && !json_is_object(joutlist))
                    goto failed;

                for (iter_out = joutlist ? json_object_iter(joutlist) : NULL; iter_out;
                     iter_out = json_object_iter_next(joutlist, iter_out))
                {
                    json_t *jout = json_object_iter_value(iter_out);
                    const char *type = json_object_iter_key(iter_out);

                    if (!json_is_object(jout))
                        goto failed;

                    if (!nthpass)
                        ++num_outs;
                    else
                    {
                        json_t *j;
                        size_t i;

                        cur_out->id = (size_t)(cur_out - cur_dev->outputs);
                        cur_out->type = DGS::string(type);

                        if (!(j = json_object_get(jout, "Value")) ||
                            !json_is_array(j) || json_array_size(j) != 2)
                            goto failed;

                        for (i = 0; i < 2; ++i)
                        {
                            json_t *elt = json_array_get(j, i);
                            json_int_t val;
                            if (!json_is_integer(elt) ||
                                (val = json_integer_value(elt)) < INT32_MIN ||
                                val > INT32_MAX)
                                goto failed;
                            cur_out->value[i] = (int32_t)val;
                        }

                        /* */

                        cur_out->display_text = DGS::stringf(
                            "%s%s%s%s%s",
                            cur_dev->display_name,
                            cur_feat->description[0] ? " | " : "",
                            cur_feat->description,
                            cur_out->type[0] ? " | " : "",
                            cur_out->type);

                        /* */

                        cur_out->feature = cur_feat;
                        cur_dev->num_outputs += 1;
                        cur_feat->num_outputs += 1;
                    }

                    if (nthpass)
                        ++cur_out;
                }

                if (nthpass)
                    ++cur_feat;
            }

            if (nthpass)
                ++cur_dev;
        }
    }
}

void SEXI::on_receive_bundle(Client *client, json_t *bundle)
{
    size_t i, n;

    if (!json_is_array(bundle))
        return;

    n = json_array_size(bundle);

    for (i = 0; i < n; ++i)
    {
        json_t *obj = json_array_get(bundle, i);
        void *iter;
        const char *type;

        if (!json_is_object(obj) ||
            !(iter = json_object_iter(obj)))
            continue;

        type = json_object_iter_key(iter);
        obj = json_object_iter_value(iter);
        on_receive_message(client, type, obj);
    }
}

void SEXI::client_send_values(Client *client)
{
    size_t i;

    assert(client->netstatus == NET_OK);

    for (i = 0; i < client->num_sinks; ++i)
    {
        Sink *sink = client->sinks[i];
        Output *out;

        if (!(sink->status & VALUE_MUST_SEND) ||
            (sink->status & VALUE_ACK_WAIT))
        {
            continue;
        }

        out = client->find_output(sink->id);

        if (out)
        {
            Feature *feat = out->feature;
            Device *dev = feat->device;

            json_t *bundle, *msg, *dict;
            json_t *cmd;
            json_t *vib;
            int32_t value;
            uint32_t id = next_msgid(&client->msgidcounter);

            dict = json_object();
            msg = json_object();
            json_object_set_new(msg, "OutputCmd", dict);
            bundle = json_array();
            json_array_append_new(bundle, msg);
            json_object_set_new(dict, "Id", json_integer(id));
            json_object_set_new(dict, "DeviceIndex", json_integer(dev->id));
            json_object_set_new(dict, "FeatureIndex", json_integer(feat->id));
            cmd = json_object();
            json_object_set_new(dict, "Command", cmd);
            vib = json_object();
            json_object_set_new(cmd, out->type, vib);
            value = out->value_from_normalized(sink->value);
            json_object_set_new(vib, "Value", json_integer(value));

            client_websocket_send(client, bundle);

            if (client->netstatus != NET_FAIL)
            {
                sink->status &= ~VALUE_MUST_SEND;
                sink->status |= VALUE_ACK_WAIT;
                sink->ack_id = id;
            }

            json_decref(bundle);
        }
    }
}

void SEXI::client_send_scan_request(Client *client)
{
    json_t *bundle, *msg, *dict;
    const char *msgtype;
    uint32_t id;

    if (!client->scan_activate.valid)
        return;

    id = next_msgid(&client->msgidcounter);
    msgtype = client->scan_activate.value ? "StartScanning" : "StopScanning";
    dict = json_object();
    msg = json_object();
    json_object_set_new(msg, msgtype, dict);
    bundle = json_array();
    json_array_append_new(bundle, msg);
    json_object_set_new(dict, "Id", json_integer(id));

    client_websocket_send(client, bundle);

    if (client->netstatus != NET_FAIL)
    {
        client->scan_activate.valid = false;
        client->scan_ack_wait_id = id;
    }

    json_decref(bundle);
}

void SEXI::client_ack_message_id(Client *client, uint32_t ack_id)
{
    size_t i;

    if (!ack_id)
        return;

    if (client->netstatus != NET_OK)
    {
        assert(false);
        return;
    }

    if (client->scan_ack_wait_id == ack_id)
    {
        client->scan_ack_wait_id = 0;
        goto ack_done;
    }

    for (i = 0; i < client->num_sinks; ++i)
    {
        Sink *sink = client->sinks[i];

        if (sink->id.server != client->server ||
            sink->id.connection != client->connectionid ||
            !(sink->status & VALUE_ACK_WAIT))
        {
            continue;
        }

        if (sink->ack_id == ack_id)
        {
            sink->status &= ~VALUE_ACK_WAIT;
            goto ack_done;
        }
    }

ack_done:
    /* */;
}

void SEXI::client_connection_fail(Client *client)
{
    if (client->netstatus == NET_NULL)
    {
        assert(false);
        return;
    }

    if (client->netstatus != NET_FAIL)
    {
        client->netstatus = NET_FAIL;
        if (client->notified)
            client->notified(FAILED_CONNECTION, client->calldata);
    }
}

bool SEXI::client_websocket_send(Client *client, json_t *jmsg)
{
    bool ok;
    char sbuf[256];
    char *buf = sbuf;
    size_t flags = JSON_COMPACT;
    size_t size;
    if (client->netstatus != NET_OK)
        return false;
    size = json_dumpb(jmsg, buf, sizeof(sbuf), flags);
    if (size == 0)
        return false;
    if (size > sizeof(sbuf))
        buf = (char *)malloc(size);
    json_dumpb(jmsg, buf, size, flags);
    ok = client_websocket_send_generic(client, buf, size, CURLWS_TEXT);
    if (buf != sbuf)
        free(buf);
    return ok;
}

bool SEXI::client_websocket_send_ping(Client *client)
{
    return client_websocket_send_generic(client, NULL, 0, CURLWS_PING);
}

bool SEXI::client_websocket_send_close(Client *client)
{
    return client_websocket_send_generic(client, NULL, 0, CURLWS_CLOSE);
}

bool SEXI::client_websocket_send_generic(Client *client, const char *text, size_t size, int what)
{
    CURLcode cc;
    CURLMcode mc;
    size_t offset = 0;
    size_t sent;

    if (client->netstatus != NET_OK)
        return false;

    while (1)
    {
        sent = 0;
        cc = curl_ws_send(
            client->easy, text + offset, size - offset,
            &sent, 0, what);
        offset += sent;

        if (cc == CURLE_OK)
        {
            if (offset == size)
                return true;
        }
        else if (cc != CURLE_AGAIN)
        {
            client_connection_fail(client);
            return false;
        }
        else /* CURLE_AGAIN */
        {
            int nfds;
            curl_waitfd waitfd = {};
            waitfd.events = CURL_POLL_OUT;
            curl_easy_getinfo(client->easy, CURLINFO_ACTIVESOCKET, &waitfd.fd);
            do
            {
                nfds = 0;
                mc = curl_multi_poll(client->multi, &waitfd, 1, 1000, &nfds);
                if (mc != CURLM_OK)
                {
                    client_connection_fail(client);
                    return false;
                }
            } while (!nfds);
        }
    }
}

bool SEXI::client_websocket_receive(Client *client)
{
    CURLcode cc;
    CURLMcode mc;
    size_t offset = 0;
    size_t recv;
    const curl_ws_frame *meta;
    bool firstrecv = true;

    if (client->netstatus != NET_OK)
        return false;

    while (1)
    {
        recv = 0;
        meta = NULL;
        cc = curl_ws_recv(
            client->easy, client->accum + offset, 8192,
            &recv, &meta);
        offset += recv;

        if (cc == CURLE_OK)
        {
            if (!(meta->flags & CURLWS_CONT) && meta->bytesleft == 0)
            {
                if (!(meta->flags & CURLWS_TEXT))
                {
                    return false;
                }
                else
                {
                    client->accsize = offset;
                    return true;
                }
            }
        }
        else if (cc != CURLE_AGAIN)
        {
            client_connection_fail(client);
            return false;
        }
        else if (firstrecv) /* CURLE_AGAIN */
        {
            return false;
        }
        else /* CURLE_AGAIN */
        {
            int nfds;
            curl_waitfd waitfd = {};
            waitfd.events = CURL_POLL_IN;
            curl_easy_getinfo(client->easy, CURLINFO_ACTIVESOCKET, &waitfd.fd);
            do
            {
                nfds = 0;
                mc = curl_multi_poll(client->multi, &waitfd, 1, 1000, &nfds);
                if (mc != CURLM_OK)
                {
                    client_connection_fail(client);
                    return false;
                }
            } while (!nfds);
        }

        firstrecv = false;
        if (client->acccap - offset < 8192)
        {
            if (client->acccap > 1048576)
            {
                client_websocket_send_close(client);
                client_connection_fail(client);
                return false;
            }
            client->acccap += 8192;
            client->accum = RENEW_ARRAY(char, client->accum, client->acccap);
        }
    }
}

bool SEX::Output_ID::equals(const Output_ID &other)
{
    return this->server == other.server &&
        this->connection == other.connection &&
        this->device == other.device &&
        this->feature == other.feature &&
        this->output == other.output;
}

SEX::Output_ID SEX::Output::make_id(const char *server, uint32_t connection)
{
    Output_ID id;
    Feature *feat = this->feature;
    Device *dev = feat->device;
    id.server = server;
    id.connection = connection;
    id.device = dev->id;
    id.feature = feat->id;
    id.device_name = dev->name;
    id.feature_desc = feat->description;
    id.output_type = this->type;
    id.output = this->id;
    return id;
}

int32_t SEX::Output::value_from_normalized(double x)
{
    int32_t b1 = this->value[0];
    int32_t b2 = this->value[1];
    bool inv = b1 > b2;
    int32_t min = (!inv) ? b1 : b2;
    int32_t max = (!inv) ? b2 : b1;
    int32_t v = b1;

    if (b1 != b2)
    {
        v = (int32_t)(min + x * (max - min) + 0.5);
        if (v < min) v = min;
        if (v > max) v = max;
        if (inv) v = max - v + min;
    }

    return v;
}

uint32_t SEXI::next_msgid(uint32_t *counter)
{
    uint32_t next;
    do { next = (*counter)++; } while (next == 0);
    return next;
}

json_t *SEXI::simple_json_message(const char *type, json_t **pdict, uint32_t *counter)
{
    json_t *bundle;
    json_t *message;
    json_t *dict;

    dict = json_object();
    json_object_set_new(dict, "Id", json_integer(next_msgid(counter)));

    message = json_object();
    json_object_set_new(message, type, dict);

    bundle = json_array();
    json_array_append_new(bundle, message);

    if (pdict)
        *pdict = dict;

    return bundle;
}
