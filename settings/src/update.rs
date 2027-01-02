//! The "Phiên bản" group of the Hệ thống tab: the version that runs and the way to a newer one.

use rune::{El, col, row, text};

use crate::controls::button;
use crate::look::{INSET, Look, NEAR, body};
use crate::parts::{Check, group, section};
use crate::state::State;

/// Holds a state that wraps, so that no state moves the buttons or what is below.
const STATUS_ROW: f32 = 56.0;

/// Where PhinKey is on the way to a newer version, which some states name.
#[derive(Clone, Debug, PartialEq)]
pub enum Update {
    Idle,
    Checking,
    Latest,
    CheckFailed,
    Available(String),
    Installing(String),
    Ready(String),
    Restarting,
    InstallFailed,
    CannotReplace,
}

impl Update {
    /// From the "update" of PhinKey's status.
    pub fn read(status: &serde_json::Value) -> Result<Update, String> {
        let unreadable = || "PhinKey gửi trạng thái cập nhật không đọc được.".to_owned();
        let version = || {
            let version = status["version"].as_str().filter(|text| !text.is_empty());
            version.map(str::to_owned).ok_or_else(unreadable)
        };
        Ok(match status["state"].as_str() {
            Some("idle") => Update::Idle,
            Some("checking") => Update::Checking,
            Some("latest") => Update::Latest,
            Some("check_failed") => Update::CheckFailed,
            Some("available") => Update::Available(version()?),
            Some("installing") => Update::Installing(version()?),
            Some("ready") => Update::Ready(version()?),
            Some("restarting") => Update::Restarting,
            Some("install_failed") => Update::InstallFailed,
            Some("cannot_replace") => Update::CannotReplace,
            _ => return Err(unreadable()),
        })
    }

    /// What is said under the running version.
    fn told(&self) -> Option<String> {
        Some(match self {
            Update::Idle => return None,
            Update::Checking => "Đang kiểm tra…".into(),
            Update::Latest => "Đã là bản mới nhất".into(),
            Update::CheckFailed => "Chưa kiểm tra được".into(),
            Update::Available(version) => format!("Có bản {version}"),
            Update::Installing(version) => format!("Đang tải bản {version}…"),
            Update::Ready(version) => {
                format!("Bản {version} đã sẵn sàng, sẽ tự cài khi đóng cửa sổ này.")
            }
            Update::Restarting => "Đang khởi động lại…".into(),
            Update::InstallFailed => "Chưa cập nhật được".into(),
            Update::CannotReplace => {
                "Không thay được ứng dụng ở chỗ hiện tại. Hãy tải bản mới về.".into()
            }
        })
    }

    /// The main one is last, at the edge, where the only one of the other states is too.
    fn buttons(&self, look: &Look) -> Vec<El> {
        let ask = |name: &str, is_main: bool, command: &'static str| {
            button(name, is_main, look).on_press(move |state: &mut State| state.command(command))
        };
        let busy =
            |name: &str, is_main: bool| button(name, is_main, look).disabled(true).opacity(0.5);
        match self {
            Update::Idle => vec![ask("Kiểm tra bản mới", false, "check_update")],
            Update::Checking => vec![busy("Kiểm tra bản mới", false)],
            Update::Latest => vec![ask("Kiểm tra lại", false, "check_update")],
            Update::CheckFailed => vec![ask("Thử lại", false, "check_update")],
            Update::Available(_) => vec![
                ask("Xem thay đổi", false, "open_releases"),
                ask("Cập nhật", true, "install_update"),
            ],
            Update::Installing(_) => vec![busy("Cập nhật", true)],
            Update::Ready(_) => vec![ask("Khởi động lại", true, "restart_update")],
            Update::Restarting => vec![busy("Khởi động lại", true)],
            Update::InstallFailed => vec![
                ask("Mở trang tải về", false, "open_releases"),
                ask("Thử lại", true, "install_update"),
            ],
            Update::CannotReplace => vec![ask("Mở trang tải về", true, "open_releases")],
        }
    }
}

pub fn view(state: &State, look: &Look) -> El {
    let mut rows = vec![status(state, look)];
    if state.update.is_some() {
        let check =
            Check::new("check_updates", "Tự kiểm tra bản mới").help("Kiểm tra mỗi ngày một lần.");
        rows.push(check.build(state, look));
    }
    section("Phiên bản", group(rows, look), look)
}

/// The version and what is known of a newer one, with what to do about it on the right.
fn status(state: &State, look: &Look) -> El {
    let line = |what: String, color| text(what).font(body()).color(color).wrap();
    let name = format!("PhinKey {}", state.version);
    let told = state.update.as_ref().and_then(Update::told);
    let words = col()
        .grow(1.0)
        .min_w(0.0)
        .flex_basis(0.0)
        .role("status")
        .child(line(name.trim_end().to_owned(), look.text))
        .children(told.map(|told| line(told, look.quiet)));
    let buttons = state.update.as_ref().map(|update| update.buttons(look));
    row()
        .w_full()
        .h(STATUS_ROW)
        .px(INSET)
        .gap(NEAR)
        .center_y()
        .child(words)
        .children(buttons.into_iter().flatten())
}
