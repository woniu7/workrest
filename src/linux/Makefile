# linux platform config. Can run `make` directly in this directory.
PLATFORM := linux
VIEW     ?= gui

CC := gcc

# Main loop backend, one platform-<name>.c each:
#   glib  GNOME GLib's GMainLoop. Mandatory for the gtk view -- GTK4 is built on it.
#   poll  A poll() loop over deadlines on the monotonic clock. Needs nothing but libc.
# Defaulted from the view so the common path never links GLib for no reason.
BACKENDS := glib poll
ifeq ($(VIEW), gtk)
    BACKEND ?= glib
else
    BACKEND ?= poll
endif

ifeq ($(filter $(BACKEND),$(BACKENDS)),)
    $(error BACKEND must be one of: $(BACKENDS))
endif
ifeq ($(VIEW)/$(BACKEND), gtk/poll)
    $(error VIEW=gtk requires BACKEND=glib: GTK4 runs on the GLib main loop)
endif

# Packages the view needs...
ifeq ($(VIEW), gui)
    PKGS := wayland-client xkbcommon # Native Wayland, see gui.c
else ifeq ($(VIEW), gtk)
    PKGS := gtk4              # Already pulls GLib in
else ifeq ($(VIEW), sdl3)
    PKGS := sdl3              # SDL3 >= 3.2, for SDL_RenderDebugText
else
    PKGS :=                   # The cli view is plain stdio
endif

# ...plus what the backend needs. VIEW=cli BACKEND=poll leaves this empty, and then nothing
# below shells out to pkg-config at all.
ifeq ($(BACKEND), glib)
    PKGS += glib-2.0
endif

# STATIC=1 links everything into the binary. Only realistic with BACKEND=poll and a musl
# toolchain: GLib is the one dependency with no usable static build on most distros (nixpkgs
# ships no libglib-2.0.a), which is exactly what the poll backend removes.
#
#   --static      makes pkg-config also emit Libs.private, i.e. the transitive dependencies a
#                 shared library would normally carry itself
#   -static-pie   keeps the default PIE hardening most distros enable (plain -static conflicts
#                 with -pie); fall back to "-static -no-pie" if a dependency is not PIC
#
# BUILD_DIR only carries triple + view, so run `make distclean` when switching between a
# static and a dynamic build -- the objects differ but nothing in the path says so.
STATIC ?= 0
ifeq ($(STATIC), 1)
    PKG_STATIC     := --static
    STATIC_LDFLAGS := -static-pie
endif

# Both are lazily expanded on purpose (`?=` and `=`, never `:=`): pkg-config then runs only
# when something is actually compiled or linked. With `:=` it would run while make merely
# reads this file, so `clean` / `distclean` / `info` would demand the view's dependencies be
# installed just to delete a directory or print a variable.
CFLAGS  ?= -Wall -O2 $(if $(PKGS),$(shell pkg-config $(PKG_STATIC) --cflags $(PKGS)))
LDFLAGS  = $(STATIC_LDFLAGS) $(if $(PKGS),$(shell pkg-config $(PKG_STATIC) --libs $(PKGS)))

include ../common.mk

# =========================
# Wayland protocol code (VIEW=gui)
# =========================
# xdg-shell is not part of libwayland-client: its glue is generated from the protocol XML that
# wayland-protocols ships. Output goes to BUILD_DIR (on the include path, see common.mk), never
# into src/, so it can not go stale against a different wayland-protocols version.
# Lazy for the same reason as CFLAGS above: no pkg-config unless the gui view is being built.
ifeq ($(VIEW), gui)
WAYLAND_SCANNER   ?= $(or $(shell pkg-config --variable=wayland_scanner wayland-scanner 2>/dev/null),wayland-scanner)
WAYLAND_PROTOCOLS ?= $(shell pkg-config --variable=pkgdatadir wayland-protocols)
XDG_SHELL_XML      = $(WAYLAND_PROTOCOLS)/stable/xdg-shell/xdg-shell.xml

$(BUILD_DIR)/xdg-shell-client-protocol.h:
	@mkdir -p $(BUILD_DIR)
	$(WAYLAND_SCANNER) client-header $(XDG_SHELL_XML) $@

$(BUILD_DIR)/xdg-shell-protocol.c:
	@mkdir -p $(BUILD_DIR)
	$(WAYLAND_SCANNER) private-code $(XDG_SHELL_XML) $@

$(BUILD_DIR)/xdg-shell-protocol.o: $(BUILD_DIR)/xdg-shell-protocol.c
	$(CC) $(CFLAGS) -c $< -o $@

# The header has to exist before gui.c is first compiled (afterwards -MMD tracks it too), and
# the generated object joins the link: the link recipe uses $^, so an extra prerequisite here
# is all it takes.
$(BUILD_DIR)/gui.o: $(BUILD_DIR)/xdg-shell-client-protocol.h
$(BUILD_DIR)/$(TARGET): $(BUILD_DIR)/xdg-shell-protocol.o
endif
