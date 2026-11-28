#include "xdgclient.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace
{

struct Client
{
    wl_display *display = nullptr;
    XdgGlobals globals;
    wl_surface *surface = nullptr;
    xdg_surface *xdgSurface = nullptr;
    xdg_toplevel *toplevel = nullptr;
    wl_buffer *buffer = nullptr;
    int delayMs = 0;
    int width = 600;
    int height = 400;
    int pendingWidth = 0;
    int pendingHeight = 0;
    bool closed = false;
};

void present(Client &client)
{
    wl_buffer *previous = client.buffer;
    client.buffer = makeSolidBuffer(client.globals.shm, client.width, client.height, 0xff30a050u);
    wl_surface_attach(client.surface, client.buffer, 0, 0);
    wl_surface_damage_buffer(client.surface, 0, 0, client.width, client.height);
    xdg_surface_set_window_geometry(client.xdgSurface, 0, 0, client.width, client.height);
    wl_surface_commit(client.surface);
    if (previous) {
        wl_buffer_destroy(previous);
    }
}

void surfaceConfigure(void *data, xdg_surface *surface, uint32_t serial)
{
    auto *client = static_cast<Client *>(data);
    std::printf("CONFIGURE serial=%u size=%dx%d\n", serial, client->pendingWidth, client->pendingHeight);
    std::fflush(stdout);
    std::this_thread::sleep_for(std::chrono::milliseconds(client->delayMs));
    xdg_surface_ack_configure(surface, serial);
    if (client->pendingWidth > 0 && client->pendingHeight > 0) {
        client->width = client->pendingWidth;
        client->height = client->pendingHeight;
    }
    present(*client);
    std::printf("ACKED serial=%u size=%dx%d\n", serial, client->width, client->height);
    std::fflush(stdout);
}

constexpr xdg_surface_listener xdgSurfaceListener {surfaceConfigure};

void toplevelConfigure(void *data, xdg_toplevel *, int32_t width, int32_t height, wl_array *)
{
    auto *client = static_cast<Client *>(data);
    client->pendingWidth = width;
    client->pendingHeight = height;
}

void markClosed(void *data, xdg_toplevel *)
{
    static_cast<Client *>(data)->closed = true;
}

constexpr xdg_toplevel_listener toplevelListener {toplevelConfigure, markClosed, ignoreToplevelBounds, ignoreToplevelCapabilities};

}

int main(int argc, char **argv)
{
    if (argc < 4) {
        std::fprintf(stderr, "usage: delayed_ack_client TITLE APP_ID DELAY_MS\n");
        return 2;
    }
    Client client;
    char *end = nullptr;
    const long delay = std::strtol(argv[3], &end, 10);
    if (end == argv[3] || *end != '\0' || delay < 0) {
        std::fprintf(stderr, "delayed_ack_client: DELAY_MS must be a non-negative integer, got '%s'\n", argv[3]);
        return 2;
    }
    client.delayMs = static_cast<int>(delay);
    client.display = wl_display_connect(nullptr);
    if (!client.display || !bindGlobals(client.display, client.globals)) {
        std::fprintf(stderr, "delayed_ack_client: no wayland display or missing globals\n");
        return 3;
    }
    client.surface = wl_compositor_create_surface(client.globals.compositor);
    client.xdgSurface = xdg_wm_base_get_xdg_surface(client.globals.shell, client.surface);
    xdg_surface_add_listener(client.xdgSurface, &xdgSurfaceListener, &client);
    client.toplevel = xdg_surface_get_toplevel(client.xdgSurface);
    xdg_toplevel_add_listener(client.toplevel, &toplevelListener, &client);
    xdg_toplevel_set_app_id(client.toplevel, argv[2]);
    xdg_toplevel_set_title(client.toplevel, argv[1]);
    wl_surface_commit(client.surface);
    while (!client.closed && wl_display_dispatch(client.display) != -1) { }
    return 0;
}
