#include "defs.h"


void Init_reflex ();
void Init_reflex_exception ();

void Init_reflex_selector ();
void Init_reflex_pointer ();
void Init_reflex_style ();
void Init_reflex_style_length ();
void Init_reflex_timer ();
void Init_reflex_filter ();

void Init_reflex_event ();
void Init_reflex_device_event ();
void Init_reflex_update_event ();
void Init_reflex_draw_event ();
void Init_reflex_frame_event ();
void Init_reflex_scroll_event ();
void Init_reflex_focus_event ();
void Init_reflex_key_event ();
void Init_reflex_text_event ();
void Init_reflex_pointer_event ();
void Init_reflex_wheel_event ();
void Init_reflex_capture_event ();
void Init_reflex_timer_event ();
void Init_reflex_contact_event ();
void Init_reflex_motion_event ();
void Init_reflex_file_event ();
void Init_reflex_color_event ();
void Init_reflex_midi_event ();
void Init_reflex_note_event ();
void Init_reflex_control_change_event ();

void Init_reflex_shape ();
void Init_reflex_polygon_shape ();
void Init_reflex_line_shape ();
void Init_reflex_rect_shape ();
void Init_reflex_ellipse_shape ();

void Init_reflex_pin ();
void Init_reflex_constraint ();
void Init_reflex_snap_constraint ();
void Init_reflex_link_constraint ();
void Init_reflex_wheel_constraint ();
void Init_reflex_chase_constraint ();

void Init_reflex_application ();
void Init_reflex_window ();
void Init_reflex_view ();
void Init_reflex_menu ();
void Init_reflex_screen ();
void Init_reflex_clipboard ();
void Init_reflex_file_dialog ();
void Init_reflex_color_picker ();

void Init_reflex_device ();
void Init_reflex_midi ();
void Init_reflex_gamepad ();

void Init_reflex_image_view ();

void Init_reflex_ai ();


extern "C" void
Init_reflex_ext ()
{
	RUCY_TRY

	Rucy::init();

	Init_reflex();
	Init_reflex_exception();

	Init_reflex_selector();
	Init_reflex_pointer();
	Init_reflex_style();
	Init_reflex_style_length();
	Init_reflex_timer();
	Init_reflex_filter();

	Init_reflex_event();
	Init_reflex_device_event();
	Init_reflex_update_event();
	Init_reflex_draw_event();
	Init_reflex_frame_event();
	Init_reflex_scroll_event();
	Init_reflex_focus_event();
	Init_reflex_key_event();
	Init_reflex_text_event();
	Init_reflex_pointer_event();
	Init_reflex_wheel_event();
	Init_reflex_capture_event();
	Init_reflex_timer_event();
	Init_reflex_contact_event();
	Init_reflex_motion_event();
	Init_reflex_file_event();
	Init_reflex_color_event();
	Init_reflex_midi_event();
	Init_reflex_note_event();
	Init_reflex_control_change_event();

	Init_reflex_shape();
	Init_reflex_polygon_shape();
	Init_reflex_line_shape();
	Init_reflex_rect_shape();
	Init_reflex_ellipse_shape();

	Init_reflex_pin();
	Init_reflex_constraint();
	Init_reflex_snap_constraint();
	Init_reflex_link_constraint();
	Init_reflex_wheel_constraint();
	Init_reflex_chase_constraint();

	Init_reflex_application();
	Init_reflex_window();
	Init_reflex_view();
	Init_reflex_menu();
	Init_reflex_screen();
	Init_reflex_clipboard();
	Init_reflex_file_dialog();
	Init_reflex_color_picker();

	Init_reflex_device();
	Init_reflex_midi();
	Init_reflex_gamepad();

	Init_reflex_image_view();

	Init_reflex_ai();

	RUCY_CATCH
}
