#include "Lib.hpp"

int main() {
    using namespace qui;

    const Colors colors = {
        .bg = { 34, 56, 67 },
        .primary = { 215, 122, 97 },
        .disabled_primary = { 216, 180, 160 },
        .text = { 239, 241, 243 },
        .text_disabled = { 219, 211, 216 },
        .shadow = { 12, 22, 28 },
        .shadow_intensity = 1.2f,
    };

    App app("Demo", colors, Transition::PopInPopOut, { .dpi_scale_mul = 1.25f, .regular_font_weight = 0.60f });

    LabeledTextBox textbox_username("Username", { .hint = "name@domain.com" });
    LabeledTextBox textbox_password("Password", { .hint = PASSWORD_HINT, .hide_content = true });
    CheckBox checkbox_remember_me("Remember me");

    auto try_login = [&]() {
        if (textbox_username.content.empty() && textbox_password.content.empty()) {
            app.swap_state("logged_state");
        } else {
            app.error_popup("Incorrect credentials", "Sign In Failed");
        }
    };
    textbox_username.on_submit = try_login;
    textbox_password.on_submit = try_login;

    VerticalList login_state_body({ .padding = 0.0f, .gap = 20.0f },
        textbox_username,
        textbox_password,
        checkbox_remember_me,
        Button("Log In", { .height = 42.0f, .expand_x = true, .on_click = try_login })
    );

    BoldText tab_title("Dashboard", { .size = TextSize::SuperTitle });
    Text tab_description(
        "Viewing Dashboard tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.",
        { .size = TextSize::SuperRegular, .wrap = true }
    );

    auto logout = [&]() {
        textbox_username.clear();
        textbox_password.clear();
        checkbox_remember_me.checked = false;
        app.swap_state("login_state");
    };

    VerticalList logged_state_body({ .padding = 5.0f, .gap = 12.0f },
        tab_title,
        tab_description,
        Spacer(0.0f, 8.0f),
        Button(Icon(Lucide::log_out), {.width = 120.0f, .height = 38.0f, .on_click = logout})
    );

    auto starting_tab = IconedText(Lucide::gauge, "Dashboard");
    TabsList tabs({
        .initial_tabs = { starting_tab },
        .available_tabs = { starting_tab, IconedText(Lucide::users, "Customers"), IconedText(Lucide::briefcase_business, "Services"), IconedText(Lucide::file_text, "Documents"), IconedText(Lucide::receipt_text, "Invoices") },
        .closable = true,
        .addable = true,
        .on_select = [&](const std::string& tab_name) {
            tab_title.content = tab_name;
            tab_description.content = "Viewing " + tab_name +
                " tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.";
        },
    });

    app.add_state("login_state",
        Window({ .mode = WindowMode::Card, .width = 280.0f },
            BoldText("Sign In", { .profile = Profile::TextDisabled }),
            login_state_body
        )
    );
    app.add_state("logged_state",
        Window({ .mode = WindowMode::Panel, .topbar_height = 60.0f },
            tabs,
            logged_state_body
        )
    );

    return app.run("login_state");
}
