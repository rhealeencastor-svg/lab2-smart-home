#include <string.h>
#include "app_web.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_http_server.h"

#define TAG "app.web"

static const char *HTML_FORM = "<html><form action=\"/\" method=\"post\">"
                               "<label for=\"switch_state\">Set switch:</label>"
                               "<select id=\"switch_state\" name=\"switch_state\">"
                               "<option value=\"ON\">ON</option>"
                               "<option value=\"OFF\">OFF</option>"
                               "</select>"
                               "<input type=\"submit\" value=\"Submit\">"
                               "</form></html>";

static set_switch_f set_sw = NULL;

void appweb_init(set_switch_f f)
{
    set_sw = f;
}

static esp_err_t handle_http_get(httpd_req_t *req)
{
    return httpd_resp_send(req, HTML_FORM, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handle_http_post(httpd_req_t *req)
{
    static const char on[] = "switch_state=ON";
    static const char off[] = "switch_state=OFF";
    char content[sizeof(off) - 1];
    size_t length = req->content_len;
    if (length != sizeof(on) - 1 && length != sizeof(off) - 1)
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Expected switch_state ON or OFF");
        // Close the session so any unread request body is discarded.
        return ESP_FAIL;
    }
    for (size_t received = 0; received < length; )
    {
        int count = httpd_req_recv(req, content + received, length - received);
        if (count <= 0)
        {
            if (count == HTTPD_SOCK_ERR_TIMEOUT)
                httpd_resp_send_err(req, HTTPD_408_REQ_TIMEOUT, NULL);
            return ESP_FAIL;
        }
        received += count;
    }

    bool turn_on = length == sizeof(on) - 1 && memcmp(content, on, length) == 0;
    if (!turn_on && (length != sizeof(off) - 1 || memcmp(content, off, length) != 0))
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid switch state");

    if (!set_sw || !set_sw(turn_on))
    {
        httpd_resp_set_status(req, "503 Service Unavailable");
        return httpd_resp_sendstr(req, "Command unavailable. Check mesh provisioning and AppKey binding.");
    }
    // Redirect so a browser refresh cannot send the previous command again.
    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/");
    return httpd_resp_send(req, NULL, 0);
}

void appweb_start_server(void)
{
    static httpd_handle_t server;
    if (server) return;

    httpd_uri_t uri_get = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = handle_http_get,
        .user_ctx = NULL};

    httpd_uri_t uri_post = {
        .uri = "/",
        .method = HTTP_POST,
        .handler = handle_http_post,
        .user_ctx = NULL};

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t instance = NULL;
    if (httpd_start(&instance, &config) != ESP_OK)
    {
        ESP_LOGE(TAG, "Could not start web server");
        return;
    }
    if (httpd_register_uri_handler(instance, &uri_get) != ESP_OK ||
        httpd_register_uri_handler(instance, &uri_post) != ESP_OK)
    {
        ESP_LOGE(TAG, "Could not register switch routes");
        httpd_stop(instance);
        return;
    }
    server = instance;
}
