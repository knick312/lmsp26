//! lms-shell (Edicion Rust) — Barra Superior y Lanzador Universal de LMS-DE
use std::process::Command;
use std::time::Duration;
use x11rb::connection::Connection;
use x11rb::protocol::xproto::*;
use x11rb::protocol::Event;
use x11rb::rust_connection::RustConnection;

const BAR_H: u16 = 34;

struct LauncherItem {
    label: &'static [u8],
    cmd: &'static str,
    x1: i16,
    x2: i16,
}

const ITEMS: &[LauncherItem] = &[
    LauncherItem { label: b" [ LMS-OS ] ",  cmd: "/usr/local/bin/lms-control-panel", x1: 8,   x2: 112 },
    LauncherItem { label: b" Terminal ",    cmd: "/usr/local/bin/lms-term",          x1: 122, x2: 215 },
    LauncherItem { label: b" Archivos ",    cmd: "/usr/local/bin/lms-files",         x1: 225, x2: 318 },
    LauncherItem { label: b" Navegador ",   cmd: "firefox",                          x1: 328, x2: 430 },
    LauncherItem { label: b" Multi-ABI ",   cmd: "/usr/local/bin/lms-exec",          x1: 440, x2: 540 },
];

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let (conn, screen_num) = RustConnection::connect(None)?;
    let screen = &conn.setup().roots[screen_num];
    let sw = screen.width_in_pixels;

    let bar = conn.generate_id()?;
    conn.create_window(
        screen.root_depth, bar, screen.root, 0, 0, sw, BAR_H, 0,
        WindowClass::INPUT_OUTPUT, screen.root_visual,
        &CreateWindowAux::new()
            .override_redirect(1)
            .background_pixel(0x0b1c38)
            .event_mask(EventMask::EXPOSURE | EventMask::BUTTON_PRESS),
    )?;
    conn.map_window(bar)?;

    let gc = conn.generate_id()?;
    conn.create_gc(gc, bar, &CreateGCAux::new().foreground(0xffffff).background(0x0b1c38))?;
    conn.flush()?;

    loop {
        while let Some(ev) = conn.poll_for_event()? {
            if let Event::ButtonPress(bp) = ev {
                for item in ITEMS {
                    if bp.event_x >= item.x1 && bp.event_x <= item.x2 {
                        let _ = Command::new("/bin/sh").args(["-c", item.cmd]).spawn();
                    }
                }
            }
        }

        conn.change_gc(gc, &ChangeGCAux::new().foreground(0x0b1c38))?;
        conn.poly_fill_rectangle(bar, gc, &[Rectangle { x: 0, y: 0, width: sw, height: BAR_H }])?;

        conn.change_gc(gc, &ChangeGCAux::new().foreground(0x00b4ff))?;
        conn.poly_line(CoordMode::ORIGIN, bar, gc, &[Point { x: 0, y: (BAR_H - 1) as i16 }, Point { x: sw as i16, y: (BAR_H - 1) as i16 }])?;

        for (idx, item) in ITEMS.iter().enumerate() {
            let bg = if idx == 0 { 0x0284c7 } else { 0x16325c };
            conn.change_gc(gc, &ChangeGCAux::new().foreground(bg))?;
            conn.poly_fill_rectangle(
                bar, gc,
                &[Rectangle { x: item.x1, y: 4, width: (item.x2 - item.x1) as u16, height: BAR_H - 8 }],
            )?;
            conn.change_gc(gc, &ChangeGCAux::new().foreground(0xffffff))?;
            conn.image_text8(bar, gc, item.x1 + 8, 21, item.label)?;
        }

        let badge = b"LMS-DE Rust | Nucleo Activo";
        if sw > 820 {
            conn.change_gc(gc, &ChangeGCAux::new().foreground(0x7dd3fc))?;
            conn.image_text8(bar, gc, (sw - 230) as i16, 21, badge)?;
        }

        conn.flush()?;
        std::thread::sleep(Duration::from_millis(350));
    }
}
