// -*- c++ -*-
#pragma once
#ifndef __REFLEX_SRC_WINDOW_H__
#define __REFLEX_SRC_WINDOW_H__


#include <vector>
#include <list>
#include <map>
#include <xot/time.h>
#include <rays/point.h>
#include <rays/image.h>
#include <rays/painter.h>
#include "reflex/window.h"
#include "reflex/view.h"
#include "reflex/menu.h"
#include "application.h"
#include "pointer.h"


namespace Reflex
{


	typedef std::list<Pointer> PointerList;


	enum {CAPTURE_ALL_EVENTS = INT_MAX};


	struct Window::Data
	{

		typedef std::vector<Pointer::ID>                 CaptureTargetIDList;

		typedef std::map<View::Ref, CaptureTargetIDList> CaptureMap;

		typedef std::vector<Xot::WeakRef<View>>          WeakViewList;

		typedef std::map<Pointer::ID, WeakViewList>      HoveredViewMap;

		enum Flag
		{

			ACTIVE                  = Xot::bit(1, FLAG_LAST),

			REDRAW                  = Xot::bit(2, FLAG_LAST),

			POINTER_THROUGH_PAUSED  = Xot::bit(3, FLAG_LAST),

			POINTER_THROUGH_ENTERED = Xot::bit(4, FLAG_LAST),

		};// Flag

		int hide_count = 1;

		uint flags;

		Painter painter;

		Image draw_cache;

		Painter draw_cache_painter;

		View::Ref root, focus;

		Menu::Ref menu;

		Point prev_position, prev_size;

		double prev_time_update, prev_time_draw, prev_fps = 0;

		int next_pointer_id         = 1;

		uint pointer_cancels        = 0;

		float pointer_through_alpha = 1;

		Pointer prev_mouse_pointer;

		PointerList prev_pointers;

		CaptureMap captures;

		HoveredViewMap hovered_views;

		Data ();

		virtual ~Data ();

		virtual bool is_valid () const = 0;

		operator bool () const
		{
			return is_valid();
		}

		bool operator ! () const
		{
			return !operator bool();
		}

	};// Window::Data


	typedef View* (*Window_CreateRootViewFun) ();

	void Window_set_create_root_view_fun (Window_CreateRootViewFun fun);

	void Window_register   (Window* win);

	void Window_unregister (Window* win);

	Application::WindowList& Window_all ();

	Window* Window_get_active ();

	void Window_skip_update_time_of_all (double seconds);


	void Window_set_focus (Window* window, View* view);

	void Window_register_capture (
		Window* window, View* view, Pointer::ID target);

	void Window_unregister_capture (
		Window* window, View* view, Pointer::ID target);

	void Window_cancel_active_pointers (Window* window);

	uint Window_get_pointer_cancels (const Window& window);

	void Window_call_close (Window* window);

	void Window_call_activate_event   (Window* window);

	void Window_call_deactivate_event (Window* window);

	void Window_call_update_event     (Window* window);

	void Window_call_draw_event       (Window* window, DrawEvent* event);

	void Window_call_frame_event      (Window* window);

	void Window_call_key_event        (
		Window* window, KeyEvent* event, bool capture = true);

	void Window_call_text_event       (
		Window* window, TextEvent* event, bool synthesize_key_events = false);

	void Window_call_pointer_event    (Window* window, PointerEvent* event);

	void Window_call_wheel_event      (Window* window, WheelEvent* event);

	void Window_call_file_event       (Window* window, FileEvent* event);

	void Window_call_midi_event       (Window* window, MIDIEvent* event);


	Window::Data* Window_create_data ();

	uint Window_default_flags ();

	void Window_initialize (Window* window);

	void Window_show (Window* window);

	void Window_hide (Window* window);

	void Window_close (Window* window);

	void        Window_set_title (      Window* window, const char* title);

	const char* Window_get_title (const Window& window);

	void   Window_set_frame (
		Window* window, coord x, coord y, coord width, coord height);

	Bounds Window_get_frame (const Window& window);

	Bounds Window_get_bounds (const Window& window);

	void Window_set_menu (Window* window, Menu* menu);

	Screen Window_get_screen (const Window& window);

	void Window_set_flags (Window* window, uint flags);

	float Window_get_pixel_density (const Window& window);

	void Window_set_pointer_through (Window* window, bool through);

	bool Window_is_pointer_over_and_uncovered (Point* position, const Window& window);


}// Reflex


#endif//EOH
