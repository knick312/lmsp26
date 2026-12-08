//! lms-wm (Edicion Rust) — Gestor de Ventanas Moderno y Ligero para LMS-DE
use std::collections::HashMap;
use std::process::Command;
use x11rb::connection::Connection;
use x11rb::protocol::xproto::*;
use x11rb::protocol::Event;
use x11rb::rust_connection::RustConnection;
use x11rb::wrapper::ConnectionExt as _;

const TOPBAR_H: u16 = 34;
const TITLE_H: u16 = 24;
const BORDER_W: u16 = 2;

struct ClientFrame {
    win: Window,
    frame: Window,
    x: i16,
    y: i16,
    w: u16,
    h: u16,
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let (conn, screen_num) = RustConnection::connect(None)?;
    let screen = &conn.setup().roots[screen_num];
    let root = screen.root;
    let sw = screen.width_in_pixels;
    let sh = screen.height_in_pixels;

    conn.change_window_attributes(
        root,
        &ChangeWindowAttributesAux::new()
            .background_pixel(0x061021)
            .event_mask(EventMask::SUBSTRUCTURE_REDIRECT | EventMask::SUBSTRUCTURE_NOTIFY),
    )?;
    conn.clear_area(false, root, 0, 0, sw, sh)?;
    conn.flush()?;

    let _ = Command::new("/usr/local/bin/lms-shell").spawn();

    let mut clients: HashMap<Window, ClientFrame> = HashMap::new();
    let mut win_to_frame: HashMap<Window, Window> = HashMap::new();
    let mut dragging: Option<(Window, i16, i16, i16, i16)> = None;

    loop {
        let event = conn.wait_for_event()?;
        match event {
            Event::MapRequest(ev) => {
                if win_to_frame.contains_key(&ev.window) { continue; }
                let geom = conn.get_geometry(ev.window)?.reply()?;
                let w = geom.width.clamp(320, sw.saturating_sub(24));
                let h = geom.height.clamp(200, sh.saturating_sub(TOPBAR_H + TITLE_H + 24));
                let x: i16 = 48;
                let y: i16 = (TOPBAR_H + 14) as i16;

                let frame = conn.generate_id()?;
                conn.create_window(
                    screen.root_depth, frame, root, x, y, w, h + TITLE_H, BORDER_W,
                    WindowClass::INPUT_OUTPUT, screen.root_visual,
                    &CreateWindowAux::new()
                        .background_pixel(0x0c2d57)
                        .border_pixel(0x00b4ff)
                        .event_mask(
                            EventMask::SUBSTRUCTURE_REDIRECT | EventMask::SUBSTRUCTURE_NOTIFY
                            | EventMask::BUTTON_PRESS | EventMask::BUTTON_RELEASE
                            | EventMask::POINTER_MOTION | EventMask::ENTER_WINDOW,
                        ),
                )?;

                conn.reparent_window(ev.window, frame, 0, TITLE_H as i16)?;
                conn.resize_window(ev.window, w as u32, h as u32)?;
                conn.map_window(ev.window)?;
                conn.map_window(frame)?;
                conn.set_input_focus(InputFocus::POINTER_ROOT, ev.window, x11rb::CURRENT_TIME)?;

                win_to_frame.insert(ev.window, frame);
                clients.insert(frame, ClientFrame { win: ev.window, frame, x, y, w, h });
                conn.flush()?;
            }
            Event::UnmapNotify(ev) => {
                if let Some(frame) = win_to_frame.remove(&ev.window) {
                    clients.remove(&frame);
                    let _ = conn.destroy_window(frame);
                    conn.flush()?;
                }
            }
            Event::EnterNotify(ev) => {
                if let Some(cf) = clients.get(&ev.event) {
                    let _ = conn.set_input_focus(InputFocus::POINTER_ROOT, cf.win, x11rb::CURRENT_TIME);
                    conn.flush()?;
                }
            }
            Event::ButtonPress(ev) => {
                if let Some(cf) = clients.get(&ev.event) {
                    conn.configure_window(cf.frame, &ConfigureWindowAux::new().stack_mode(StackMode::ABOVE))?;
                    if ev.event_y < TITLE_H as i16 {
                        if ev.event_x >= (cf.w as i16 - 26) {
                            let _ = conn.kill_client(cf.win);
                        } else {
                            dragging = Some((cf.frame, ev.root_x, ev.root_y, cf.x, cf.y));
                        }
                    }
                    conn.flush()?;
                }
            }
            Event::MotionNotify(ev) => {
                if let Some((frame, sx, sy, ox, oy)) = dragging {
                    if let Some(cf) = clients.get_mut(&frame) {
                        cf.x = ox + (ev.root_x - sx);
                        cf.y = (oy + (ev.root_y - sy)).max(TOPBAR_H as i16);
                        conn.configure_window(frame, &ConfigureWindowAux::new().x(cf.x as i32).y(cf.y as i32))?;
                        conn.flush()?;
                    }
                }
            }
            Event::ButtonRelease(_) => { dragging = None; }
            _ => {}
        }
    }
}
