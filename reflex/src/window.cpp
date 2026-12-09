#include "window.h"


#include <assert.h>
#include <math.h>
#include <algorithm>
#include <set>
#include <rays/rays.h>
#include "reflex/exception.h"
#include "reflex/debug.h"
#include "application.h"
#include "view.h"
#include "event.h"
#include "midi.h"
#include "rays.h"


namespace Reflex
{


	using PointerMap            = std::map<Pointer::ID, Pointer>;

	using ExtractedPointerIDSet = std::set<Pointer::ID>;

	using CaptureTargetIDList   = Window::Data::CaptureTargetIDList;

	using WeakViewList          = Window::Data::WeakViewList;


	Window::Data::Data ()
	:	flags(Window_default_flags() | REDRAW)
	{
		prev_time_update = prev_time_draw = Xot::time();
	}

	Window::Data::~Data ()
	{
	}


	static Window_CreateRootViewFun create_root_view_fun = NULL;

	void
	Window_set_create_root_view_fun (Window_CreateRootViewFun fun)
	{
		create_root_view_fun = fun;
	}

	static View*
	create_root_view ()
	{
		return create_root_view_fun ? create_root_view_fun() : new View();
	}

	void
	Window_register (Window* win)
	{
		auto& all = Window_all();

		auto it = std::find(all.begin(), all.end(), win);
		if (it != all.end())
			invalid_state_error(__FILE__, __LINE__);

		all.push_back(win);
	}

	void
	Window_unregister (Window* win)
	{
		auto& all = Window_all();

		auto it = std::find(all.begin(), all.end(), win);
		if (it == all.end()) return;

		all.erase(it);
	}

	Application::WindowList&
	Window_all ()
	{
		static Application::WindowList windows;
		return windows;
	}

	Window*
	Window_get_active ()
	{
		for (auto& w : Window_all())
		{
			if (Xot::has_flag(w->self->flags, Window::Data::ACTIVE))
				return w;
		}
		return NULL;
	}

	void
	Window_skip_update_time_of_all (double seconds)
	{
		for (auto& window : Window_all())
			window->self->prev_time_update += seconds;
	}


	void
	Window_set_focus (Window* window, View* view)
	{
		if (!window)
			argument_error(__FILE__, __LINE__);
		if (!view)
			argument_error(__FILE__, __LINE__);

		View* current = window->self->focus.get();
		if (current == view) return;

		window->self->focus.reset(view);

		if (current)
		{
			FocusEvent e(FocusEvent::BLUR, view, current);
			current->on_focus(&e);
			current->redraw();
		}

		if (view)
		{
			FocusEvent e(FocusEvent::FOCUS, view, current);
			view->on_focus(&e);
			view->redraw();
		}
	}

	void
	Window_register_capture (Window* window, View* view, Pointer::ID target)
	{
		if (!view)
			argument_error(__FILE__, __LINE__);

		if (view->window() != window)
			invalid_state_error(__FILE__, __LINE__);

		if (target < 0) return;

		auto& targets = window->self->captures[view];
		if (std::find(targets.begin(), targets.end(), target) != targets.end())
			return;

		targets.insert(
			target == CAPTURE_ALL_EVENTS ? targets.begin() : targets.end(),
			target);
	}

	void
	Window_unregister_capture (Window* window, View* view, Pointer::ID target)
	{
		if (!view)
			argument_error(__FILE__, __LINE__);

		auto captures_it = window->self->captures.find(view);
		if (captures_it == window->self->captures.end()) return;

		auto& targets   = captures_it->second;
		auto targets_it = std::find(targets.begin(), targets.end(), target);
		if (targets_it == targets.end()) return;

		targets.erase(targets_it);
	}

	static void
	cleanup_captures (Window* window)
	{
		assert(window);

		auto& caps = window->self->captures;
		for (auto it = caps.begin(), end = caps.end(); it != end;)
		{
			auto t = it++;
			if (t->second.empty()) caps.erase(t);
		}
	}

	static const uint MOUSE_BUTTONS =
		Pointer::MOUSE_LEFT  |
		Pointer::MOUSE_RIGHT |
		Pointer::MOUSE_MIDDLE;

	void
	Window_cancel_active_pointers (Window* window)
	{
		assert(window);

		// synthesizes a cancel for every pointer being pressed and delivers
		// it through the normal path, so the existing up/cancel handling
		// releases captures and pressed states

		Window::Data* self = window->self.get();

		double now = Xot::time();

		PointerEvent event;

		const auto& mouse = self->prev_mouse_pointer;
		uint pressed      = Pointer_mask_flag(mouse, MOUSE_BUTTONS);
		if (pressed != 0)
		{
			Pointer pointer = mouse;
			Pointer_set_types(&pointer, Pointer::MOUSE | pressed);
			Pointer_set_action(&pointer, Pointer::CANCEL);
			Pointer_set_time(&pointer, now);
			PointerEvent_add_pointer(&event, pointer);
		}

		for (const auto& p : self->prev_pointers)
		{
			if (!p.down()) continue;
			Pointer pointer = p;
			Pointer_set_action(&pointer, Pointer::CANCEL);
			Pointer_set_time(&pointer, now);
			PointerEvent_add_pointer(&event, pointer);
		}

		if (event.empty()) return;

		++self->pointer_cancels;
		Window_call_pointer_event(window, &event);
	}

	uint
	Window_get_pointer_cancels (const Window& window)
	{
		return window.self->pointer_cancels;
	}

	void
	Window_call_close (Window* window)
	{
		if (!window) return;

		Application_guard([&]()
		{
			window->close();
		});
	}

	void
	Window_call_activate_event (Window* window)
	{
		if (!window) return;

		Application_guard([&]()
		{
			Xot::add_flag(&window->self->flags, Window::Data::ACTIVE);

			Event e;
			window->on_activate(&e);
			if (e.is_blocked()) return;

			View_activate_tree(window->root(), &e);
		});
	}

	void
	Window_call_deactivate_event (Window* window)
	{
		if (!window) return;

		Application_guard([&]()
		{
			Xot::remove_flag(&window->self->flags, Window::Data::ACTIVE);

			Event e;
			window->on_deactivate(&e);
			if (e.is_blocked()) return;

			View_deactivate_tree(window->root(), &e);
		});
	}

	static bool
	is_pointer_through_by_alpha (const Window::Data& self)
	{
		return
			Xot::has_flag(self.flags, Window::FLAG_POINTER_THROUGH) &&
			self.pointer_through_alpha < 1;
	}

	static bool
	has_pressed_pointer (const Window::Data& self)
	{
		if (Pointer_mask_flag(self.prev_mouse_pointer, MOUSE_BUTTONS) != 0)
			return true;

		for (const auto& p : self.prev_pointers)
		{
			if (p.down())
				return true;
		}
		return false;
	}

	static float
	get_cache_alpha (Window* window, const Point& position)
	{
		Window::Data* self = window->self.get();
		if (!self->draw_cache)
			return 0;

		Rays::activate_offscreen_context();

		Point pos = position - window->bounds().position();
		Color color;
		bool ret = Rays::Painter_get_pixel(
			&color, &self->draw_cache_painter, pos.x, pos.y);
		return ret ? color.alpha : 0;
	}

	static bool
	use_draw_cache (const Window::Data& self)
	{
		return is_pointer_through_by_alpha(self);
	}

	static void
	apply_pointer_through (Window* window)
	{
		using Data = Window::Data;

		Data* self = window->self.get();

		if (!is_pointer_through_by_alpha(*self))
		{
			Xot::remove_flag(
				&self->flags,
				Data::POINTER_THROUGH_PAUSED | Data::POINTER_THROUGH_ENTERED);
		}

		Window_set_pointer_through(
			window,
			Xot::has_flag(self->flags, Window::FLAG_POINTER_THROUGH) &&
			!Xot::has_flag(self->flags, Data::POINTER_THROUGH_PAUSED));

		if (use_draw_cache(*self) && !self->draw_cache)
			window->redraw();
	}

	static bool is_inside_window (Window* window, const Point& position);

	static void call_pointer_event (Window* window, PointerEvent* event);

	static void
	update_pointer_through (Window* window)
	{
		using Data = Window::Data;

		Data* self = window->self.get();
		if (!is_pointer_through_by_alpha(*self))
			return;
		if (has_pressed_pointer(*self))
			return;

		Point pos;
		bool over_and_uncov = Window_is_pointer_over_and_uncovered(&pos, *window);
		bool inside         = over_and_uncov && is_inside_window(window, pos);
		bool opaque         =
			over_and_uncov &&
			(!inside || get_cache_alpha(window, pos) > self->pointer_through_alpha);
		if (opaque != Xot::has_flag(self->flags, Data::POINTER_THROUGH_PAUSED))
		{
			Xot::update_flag(&self->flags, Data::POINTER_THROUGH_PAUSED, opaque);
			apply_pointer_through(window);
		}

		bool entered = opaque && inside;
		if (entered == Xot::has_flag(self->flags, Data::POINTER_THROUGH_ENTERED))
			return;

		Xot::update_flag(&self->flags, Data::POINTER_THROUGH_ENTERED, entered);

		PointerEvent event;
		PointerEvent_add_pointer(&event, Pointer(
			0, Pointer::MOUSE,
			entered ? Pointer::ENTER : Pointer::LEAVE,
			entered ? pos            : self->prev_mouse_pointer.position(),
			0, 0, false, Xot::time()));
		call_pointer_event(window, &event);
	}

	void
	Window_call_update_event (Window* window)
	{
		Application_guard([&]()
		{
			Window::Data* self = window->self.get();

			MIDI_process_events();

			update_pointer_through(window);

			double now = Xot::time();
			UpdateEvent e(now, std::max(now - self->prev_time_update, 0.0));
			self->prev_time_update = now;

			window->on_update(&e);
			if (!e.is_blocked())
				View_update_tree(window->root(), e);
		});
	}

	static void
	setup_draw_cache (Window::Data* self, const Bounds& bounds, float density)
	{
		int w = (int) ceil(bounds.width);
		int h = (int) ceil(bounds.height);
		if (w == 0 || h == 0 || !use_draw_cache(*self))
		{
			if (self->draw_cache)
			{
				self->draw_cache         = Image();
				self->draw_cache_painter = Painter();
			}
			return;
		}

		Image& cache = self->draw_cache;
		if (
			!cache ||
			cache.width()         != w ||
			cache.height()        != h ||
			cache.pixel_density() != density)
		{
			self->draw_cache         = Image(w, h, Rays::RGBA, density);
			self->draw_cache_painter = self->draw_cache.painter();
		}
	}

	static void
	draw_window (Window* window, DrawEvent* event)
	{
		Painter* painter = event->painter();
		Bounds bounds    = event->bounds();

		painter->begin();
		painter->push_state();
		{
			painter->clear();

			// the canvas can not have a negative origin, so shift the painter
			if (bounds.x != 0 || bounds.y != 0)
				painter->translate(-bounds.x, -bounds.y);

			window->on_draw(event);
			if (!event->is_blocked())
			{
				View_draw_tree(
					window->root(), event, -bounds.position(), bounds.dup().move_to(0));
			}
		}
		painter->pop_state();
		painter->end();
	}

	void
	Window_call_draw_event (Window* window, DrawEvent* event)
	{
		if (!window)
			argument_error(__FILE__, __LINE__);
		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			Window::Data* self = window->self.get();

			Painter* painter = window->painter();
			if (!painter)
				Xot::invalid_state_error(__FILE__, __LINE__);

			Bounds bounds = window->bounds();
			setup_draw_cache(self, bounds, painter->pixel_density());

			DrawEvent_set_painter(event, painter);
			DrawEvent_set_bounds(event, bounds);

			if (self->draw_cache)
			{
				painter->bind(self->draw_cache);
				draw_window(window, event);
				painter->unbind();

				painter->begin();
				painter->push_state();
				{
					painter->clear();
					painter->set_fill(1);
					painter->no_stroke();
					painter->no_shader();
					painter->image(self->draw_cache, 0, 0);
				}
				painter->pop_state();
				painter->end();
			}
			else
				draw_window(window, event);
		});
	}

	void
	Window_call_frame_event (Window* window)
	{
		if (!window) return;

		Application_guard([&]()
		{
			Rays::Bounds b              = window->frame();
			Rays::Point dpos            = b.position() - window->self->prev_position;
			Rays::Point dsize           = b.size()     - window->self->prev_size;
			window->self->prev_position = b.position();
			window->self->prev_size     = b.size();

			if (dpos == 0 && dsize == 0) return;

			FrameEvent e(b, dpos.x, dpos.y, 0, dsize.x, dsize.y, 0);
			if (dpos  != 0) window->on_move(&e);
			if (dsize != 0)
			{
				Rays::Bounds b = window->frame();
				b.move_to(0);

				Painter* p = window->painter();
				if (p) p->canvas(window->bounds().move_to(0), p->pixel_density());

				if (window->root())
					View_set_frame(window->root(), b);

				window->on_resize(&e);
			}
		});
	}

	static bool
	is_capturing (
		const View* view, const CaptureTargetIDList& targets, View::Capture type)
	{
		return
			!targets.empty() &&
			targets[0] == CAPTURE_ALL_EVENTS &&
			(view->capture() & type) == type;
	}

	static void
	each_capture (Window* window, auto&& fun)
	{
		assert(window);

		auto& captures = window->self->captures;

		ViewList views;
		views.reserve(captures.size());
		for (const auto& [view, targets] : captures)
			views.emplace_back(view);

		for (auto& view : views)
		{
			if (!view->window()) continue;

			auto it = captures.find(view);
			if (it == captures.end() || it->second.empty()) continue;

			fun(const_cast<View*>(view.get()), it->second);
		}
	}

	static void
	each_capturing_view (Window* window, View::Capture type, auto&& fun)
	{
		each_capture(window, [&](View* view, const CaptureTargetIDList& targets)
		{
			if (is_capturing(view, targets, type))
				fun(view);
		});
	}

	void
	Window_call_key_event (Window* window, KeyEvent* event, bool capture)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			window->on_key(event);

			if (!event->is_blocked())
			{
				switch (event->action())
				{
					case KeyEvent::DOWN: window->on_key_down(event); break;
					case KeyEvent::UP:   window->on_key_up(event);   break;
					default: break;
				}
			}

			if (capture && !event->is_blocked())
			{
				each_capturing_view(window, View::CAPTURE_KEY, [&](View* view)
				{
					KeyEvent e = event->dup();
					KeyEvent_set_captured(&e, true);
					View_call_key_event(view, &e);

					if (e.is_blocked()) event->block();
				});
			}

			if (!event->is_blocked() && window->self->focus)
				View_call_key_event(window->self->focus.get(), event);

			if (capture)
				cleanup_captures(window);
		});
	}

	void
	Window_call_text_event (
		Window* window, TextEvent* event, bool synthesize_key_events)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			window->on_text(event);
			if (event->is_blocked()) return;

			switch (event->action())
			{
				case TextEvent::PREEDIT: window->on_text_preedit(event); break;
				case TextEvent::COMMIT:  window->on_text_commit(event);  break;
				default: break;
			}
			if (event->is_blocked()) return;

			if (window->self->focus)
			{
				View_call_text_event(window->self->focus.get(), event);
				if (event->is_blocked()) return;
			}

			if (synthesize_key_events)
			{
				KeyEvent down(KeyEvent::DOWN, event->text(), KEY_NONE);
				KeyEvent up(  KeyEvent::UP,   event->text(), KEY_NONE);
				Window_call_key_event(window, &down, false);
				Window_call_key_event(window, &up,   false);
			}
		});
	}

	static bool
	need_next_pointer_id (const Pointer& pointer, const Pointer& prev_pointer)
	{
		return
			     pointer.action() == Pointer::DOWN ||
			prev_pointer.action() == Pointer::UP   ||
			prev_pointer.action() == Pointer::CANCEL;
	}

	static Pointer::ID
	get_next_pointer_id (Window* window)
	{
		return window->self->next_pointer_id++;
	}

	static void
	setup_mouse_pointer (Window* window, Pointer* pointer)
	{
		Window::Data* self = window->self.get();

		auto& prev_pointer = self->prev_mouse_pointer;

		auto id    = prev_pointer ? prev_pointer.id() : get_next_pointer_id(window);
		auto* down = prev_pointer.down();
		if (
			Pointer_mask_flag(prev_pointer, MOUSE_BUTTONS) == 0 &&
			need_next_pointer_id(*pointer, prev_pointer))
		{
			id   = get_next_pointer_id(window);
			down = NULL;
		}

		Pointer_set_id(pointer, id);
		Pointer_add_flag(pointer, Pointer_mask_flag(prev_pointer, MOUSE_BUTTONS));
		Pointer_set_prev(pointer, &prev_pointer);
		Pointer_set_down(pointer, down);

		auto action = pointer->action();
		if (action == Pointer::DOWN)
			Pointer_add_flag(pointer, pointer->types() & MOUSE_BUTTONS);

		prev_pointer = *pointer;
		Pointer_set_prev(&prev_pointer, NULL);

		if (action == Pointer::UP || action == Pointer::CANCEL)
			Pointer_remove_flag(&prev_pointer, prev_pointer.types() & MOUSE_BUTTONS);
	}

	static PointerList::const_iterator
	find_prev_pointer (const Pointer& pointer, const PointerList& prev_pointers)
	{
		const auto* sys_id   = Pointer_get_system_id(pointer);
		const auto* prev_pos = Pointer_get_prev_position(pointer);

		return std::find_if(
			prev_pointers.begin(), prev_pointers.end(),
			[&](const Pointer& p)
			{
				if (sys_id)
				{
					const auto* id = Pointer_get_system_id(p);
					if (id && *id == *sys_id) return true;
				}
				return prev_pos && *prev_pos == p.position();
			});
	}

	static bool
	is_last_pointer_event (const Pointer& pointer)
	{
		auto action = pointer.action();
		if (action == Pointer::UP || action == Pointer::CANCEL)
		{
			// a mouse cursor and a floatable pen (Apple Pencil) survive their
			// up/cancel; a finger or non-floatable pen ends here.
			return
				!(pointer.types() & Pointer::MOUSE) &&
				!Pointer_is_floatable(pointer);
		}
		return action == Pointer::LEAVE;
	}

	static void
	setup_pointer (Window* window, Pointer* pointer)
	{
		Window::Data* self = window->self.get();

		PointerList& prev_pointers  = self->prev_pointers;
		auto it                     = find_prev_pointer(*pointer, prev_pointers);
		const Pointer* prev_pointer = it != prev_pointers.end() && *it ? &*it : NULL;

		if (prev_pointer)
		{
			if (need_next_pointer_id(*pointer, *prev_pointer))
				Pointer_set_id(pointer, get_next_pointer_id(window));
			else
			{
				Pointer_set_id(pointer, prev_pointer->id());
				Pointer_set_down(pointer, prev_pointer->down());
			}
			Pointer_set_floatable(pointer, Pointer_is_floatable(*prev_pointer));
			Pointer_set_prev(pointer, prev_pointer);
			prev_pointers.erase(it);
		}
		else
			Pointer_set_id(pointer, get_next_pointer_id(window));

		if (!is_last_pointer_event(*pointer))
		{
			prev_pointers.emplace_back(*pointer);
			Pointer_set_prev(&prev_pointers.back(), NULL);
		}
	}

	static void
	reject_unpaired_up_pointers (PointerEvent* event)
	{
		// a canceled pointer must deliver nothing until its next down, so
		// an up whose down was never delivered stays silent

		std::vector<Pointer::ID> ids;
		PointerEvent_each_pointer(event, [&](const auto& pointer)
		{
			if (pointer.action() == Pointer::UP && !pointer.down())
				ids.emplace_back(pointer.id());
		});

		for (auto id : ids)
			PointerEvent_erase_pointer(event, id);
	}

	static void
	setup_pointer_event (Window* window, PointerEvent* event)
	{
		for (size_t i = 0; i < event->size(); ++i)
		{
			Pointer& pointer = PointerEvent_pointer_at(event, i);
			if (pointer.types() & Pointer::MOUSE)
				setup_mouse_pointer(window, &pointer);
			else
				setup_pointer(window, &pointer);
		}

		reject_unpaired_up_pointers(event);
	}

	static void
	get_views_capturing_all_pointers (Window* window, ViewList* result)
	{
		assert(window && result);

		result->clear();
		for (const auto& [view, targets] : window->self->captures)
		{
			if (is_capturing(view.get(), targets, View::CAPTURE_POINTER))
				result->emplace_back(view);
		}
	}

	static void
	capture_all_pointers (
		Window* window, const PointerEvent& event, ViewList& views_capturing_all)
	{
		assert(window);

		if (views_capturing_all.empty()) return;

		PointerEvent_each_pointer(&event, [&](const auto& pointer)
		{
			if (pointer.action() == Pointer::DOWN)
			{
				for (auto& view : views_capturing_all)
					Window_register_capture(window, view, pointer.id());
			}
		});
	}

	static void
	extract_pointer (
		PointerEvent* event, ExtractedPointerIDSet* extracteds,
		const Pointer& pointer)
	{
		PointerEvent_add_pointer(event, pointer);
		extracteds->insert(pointer.id());
	}

	static void
	extract_targeted_pointers (
		PointerEvent* event, ExtractedPointerIDSet* extracteds,
		const CaptureTargetIDList& targets, const PointerMap& pointers)
	{
		assert(event->empty());

		for (auto pointer_id : targets)
		{
			auto it = pointers.find(pointer_id);
			if (it != pointers.end())
				extract_pointer(event, extracteds, it->second);
		}
	}

	static void
	capture_targeted_pointers_and_call_events (
		ExtractedPointerIDSet* extracteds, bool* blocked,
		Window* window, const PointerMap& pointers)
	{
		each_capture(window, [&](View* view, const CaptureTargetIDList& targets)
		{
			PointerEvent event;
			PointerEvent_set_captured(&event, true);
			extract_targeted_pointers(&event, extracteds, targets, pointers);
			if (event.empty()) return;

			PointerEvent_to_view_coord(&event, view);
			View_call_pointer_event(view, &event);

			if (event.is_blocked()) *blocked = true;
		});
	}

	static void
	extract_hovering_pointers (
		PointerEvent* event, ExtractedPointerIDSet* extracteds,
		const PointerMap& pointers)
	{
		assert(event && event->empty() && extracteds);

		for (const auto& [_, pointer] : pointers)
		{
			// dragging pointers is captured as a targeted
			if (pointer.is_drag()) continue;

			extract_pointer(event, extracteds, pointer);
		}
	}

	static void
	capture_hovering_pointers_and_call_events (
		ExtractedPointerIDSet* extracteds, bool* blocked,
		const ViewList& views_capturing_all, const PointerMap& pointers)
	{
		assert(extracteds);

		if (views_capturing_all.empty()) return;

		PointerEvent event;
		PointerEvent_set_captured(&event, true);
		extract_hovering_pointers(&event, extracteds, pointers);
		if (event.empty()) return;

		for (auto& view : views_capturing_all)
		{
			if (!view->window()) continue;

			PointerEvent e = event.dup();
			PointerEvent_to_view_coord(&e, view);
			View_call_pointer_event(const_cast<View*>(view.get()), &e);

			if (e.is_blocked()) *blocked = true;
		}
	}

	static void
	erase_extracted_pointers (
		PointerMap* pointers, const ExtractedPointerIDSet& extracteds)
	{
		assert(pointers);

		for (auto id : extracteds)
		{
			auto it = pointers->find(id);
			if (it != pointers->end()) pointers->erase(it);
		}
	}

	static void
	erase_extracted_pointers (
		PointerEvent* event, const ExtractedPointerIDSet& extracteds)
	{
		assert(event);

		for (auto id : extracteds)
			PointerEvent_erase_pointer(event, id);
	}

	static void
	call_captured_pointer_events (Window* window, PointerEvent* event)
	{
		assert(window && event);

		ViewList views_capturing_all;
		get_views_capturing_all_pointers(window, &views_capturing_all);
		capture_all_pointers(window, *event, views_capturing_all);

		PointerMap pointers;
		PointerEvent_each_pointer(event, [&](const auto& pointer)
		{
			if (pointer.id() >= 0) pointers[pointer.id()] = pointer;
		});

		ExtractedPointerIDSet extracteds;
		bool blocked = false;

		capture_targeted_pointers_and_call_events(
			&extracteds, &blocked, window, pointers);
		erase_extracted_pointers(&pointers, extracteds);

		capture_hovering_pointers_and_call_events(
			&extracteds, &blocked, views_capturing_all, pointers);
		erase_extracted_pointers(event, extracteds);

		if (blocked) event->block();
	}

	static bool
	is_inside_window (Window* window, const Point& position)
	{
		return window->root() && window->bounds().is_include(position);
	}

	static bool
	is_inside_window (Window* window, const Pointer& pointer)
	{
		// a boundary event says which side the pointer came out on and is taken
		// at its word; the position it carries cannot be, since sdl reports the
		// last one inside and win32 the one under a menu
		auto action = pointer.action();
		if (action == Pointer::ENTER) return true;
		if (action == Pointer::LEAVE) return false;

		// a pointer that ends here is nowhere afterwards: a lifted finger, or a
		// pen taken out of hover range
		return
			is_inside_window(window, pointer.position()) &&
			!is_last_pointer_event(pointer);
	}

	static Pointer::Action
	get_window_boundary_transition (Window* window, const Pointer& pointer)
	{
		const Pointer* prev = pointer.prev();
		bool  is_inside =         is_inside_window(window, pointer);
		bool was_inside = prev && is_inside_window(window, *prev);

		if ( is_inside && !was_inside) return Pointer::ENTER;
		if (!is_inside &&  was_inside) return Pointer::LEAVE;
		return Pointer::ACTION_NONE;
	}

	static void
	call_pointer_window_boundary_events (
		Window* window, const auto& pointers, Pointer::Action action)
	{
		for (const auto& pointer : pointers)
		{
			if (get_window_boundary_transition(window, pointer) != action)
				continue;

			Pointer p = pointer;
			Pointer_set_action(&p, action);

			PointerEvent event(&p, 1);
			window->on_pointer(&event);
			if (event.is_blocked()) continue;

			if (action == Pointer::ENTER)
				window->on_pointer_enter(&event);
			else
				window->on_pointer_leave(&event);
		}
	}

	static void
	get_current_hovered_views (
		ViewList* result, Window* window, const Pointer& pointer)
	{
		if (pointer.is_drag())
		{
			// while dragging, only the capturing view(s) take part in enter/leave,
			// tested against their own frame; views merely passed over are ignored.
			for (auto& [view, targets] : window->self->captures)
			{
				if (!view->window()) continue;
				if (std::find(targets.begin(), targets.end(), pointer.id()) == targets.end())
					continue;

				Point pos = view->from_window(pointer.position());
				if (Bounds(view->frame().size()).is_include(pos))
					result->emplace_back(view);
			}
		}
		else
			View_get_hovered_views(result, window->root(), pointer.position());
	}

	static WeakViewList*
	get_prev_hovered_views (Window* window, const Pointer& pointer)
	{
		// a mouse pointer gets a fresh id on every click, so follow the prev()
		// chain to keep tracking the same physical pointer across id changes.
		auto& map = window->self->hovered_views;

		auto it = map.find(pointer.id());
		if (
			it == map.end() &&
			pointer.prev() && pointer.prev()->id() != pointer.id())
		{
			auto prev_it = map.find(pointer.prev()->id());
			if (prev_it != map.end())
			{
				it = map.emplace(pointer.id(), std::move(prev_it->second)).first;
				map.erase(prev_it);
			}
		}

		return it != map.end() ? &it->second : NULL;
	}

	static void
	call_pointer_boundary_event (
		View* view, const Pointer& pointer, Pointer::Action action)
	{
		if (!view->window()) return;

		Pointer p = pointer;
		Pointer_set_action(&p, action);

		PointerEvent event(&p, 1);
		PointerEvent_to_view_coord(&event, view);
		View_call_pointer_event(view, &event);
	}

	static void
	call_pointer_boundary_events (
		Window* window, const Pointer& pointer, ViewList* news)
	{
		ViewList olds;
		if (auto* weak_views = get_prev_hovered_views(window, pointer))
		{
			for (auto& view : *weak_views)
				if (view) olds.emplace_back(view.get());

			for (auto it = olds.rbegin(); it != olds.rend(); ++it)
			{
				if (std::find(news->begin(), news->end(), it->get()) != news->end())
					continue;
				call_pointer_boundary_event(it->get(), pointer, Pointer::LEAVE);
			}
		}

		for (auto& view : *news)
		{
			if (std::find(olds.begin(), olds.end(), view.get()) != olds.end())
				continue;
			call_pointer_boundary_event(view.get(), pointer, Pointer::ENTER);
		}

		auto& map = window->self->hovered_views;
		if (news->empty())
			map.erase(pointer.id());
		else
			map[pointer.id()] = WeakViewList(news->begin(), news->end());
	}

	static void
	call_pointer_enter_events (Window* window, const auto& pointers)
	{
		for (const auto& pointer : pointers)
		{
			auto a = pointer.action();
			if (a == Pointer::DOWN || a == Pointer::MOVE || a == Pointer::ENTER)
			{
				ViewList views;
				get_current_hovered_views(&views, window, pointer);
				call_pointer_boundary_events(window, pointer, &views);
			}
		}
	}

	static void
	call_pointer_leave_events (Window* window, const auto& pointers)
	{
		for (const auto& pointer : pointers)
		{
			auto a = pointer.action();
			if (a == Pointer::UP || a == Pointer::CANCEL || a == Pointer::LEAVE)
			{
				// a pointer that survives this event keeps hovering whatever is under
				// it; a pointer that ends here hovers nothing and leaves every view.
				ViewList views;
				if (!is_last_pointer_event(pointer))
					get_current_hovered_views(&views, window, pointer);
				call_pointer_boundary_events(window, pointer, &views);
			}
		}
	}

	static void
	do_call_pointer_event (Window* window, PointerEvent* event)
	{
		auto action   = (*event)[0].action();
		bool boundary = action == Pointer::ENTER || action == Pointer::LEAVE;

		std::vector<Pointer> pointers;
		PointerEvent_each_pointer(event, [&](const auto& p)
		{
			pointers.emplace_back(p);
		});

		call_pointer_window_boundary_events(window, pointers, Pointer::ENTER);
		call_pointer_enter_events(window, pointers);

		if (!boundary)
		{
			uint cancels           = Window_get_pointer_cancels(*window);
			auto block_if_canceled = [&]()
			{
				if (Window_get_pointer_cancels(*window) != cancels)
					event->block();
				return event->is_blocked();
			};

			window->on_pointer(event);

			if (!block_if_canceled())
			{
				switch (action)
				{
					case Pointer::DOWN:   window->on_pointer_down(event);   break;
					case Pointer::UP:     window->on_pointer_up(event);     break;
					case Pointer::MOVE:   window->on_pointer_move(event);   break;
					case Pointer::CANCEL: window->on_pointer_cancel(event); break;
					default: break;
				}
			}

			if (!block_if_canceled())
				call_captured_pointer_events(window, event);

			if (!block_if_canceled())
			{
				PointerEvent_update_for_child_view(event, window->root());
				View_call_pointer_event(window->root(), event);
			}
		}

		call_pointer_leave_events(window, pointers);
		call_pointer_window_boundary_events(window, pointers, Pointer::LEAVE);
	}

	static void
	call_pointer_event (Window* window, PointerEvent* event)
	{
		Application_guard([&]()
		{
			setup_pointer_event(window, event);
			if (!event->empty())
				do_call_pointer_event(window, event);

			cleanup_captures(window);
		});
	}

	void
	Window_call_pointer_event (Window* window, PointerEvent* event)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		const Window::Data& self = *window->self;

		if (is_pointer_through_by_alpha(self) && !event->empty())
		{
			// with pointers going through by alpha, update_pointer_through()
			// decides when the pointer is in the content area, so the native
			// enter and leave at the edge are dropped, and so is any event in
			// the content area before it says the pointer is there: macos moves
			// the key window's pointer wherever it is, ignored or not, and a
			// move from the titlebar lands a frame before the pixel under it
			// is judged

			const auto& pointer0 = (*event)[0];
			auto action          = pointer0.action();
			if (action == Pointer::ENTER || action == Pointer::LEAVE)
				return;

			if (
				!Xot::has_flag(self.flags, Window::Data::POINTER_THROUGH_ENTERED) &&
				is_inside_window(window, pointer0.position()))
			{
				return;
			}
		}

		call_pointer_event(window, event);
	}

	void
	Window_call_wheel_event (Window* window, WheelEvent* event)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			if (!event->is_blocked())
				window->on_wheel(event);

			if (!event->is_blocked())
				View_call_wheel_event(window->root(), event);
		});
	}

	void
	Window_call_file_event (Window* window, FileEvent* event)
	{
		if (!window)
			argument_error(__FILE__, __LINE__);
		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			window->on_file(event);
			if (event->is_blocked()) return;

			switch (event->action())
			{
				case FileEvent::OPEN: window->on_file_open(event); break;
				case FileEvent::SAVE: window->on_file_save(event); break;
				default: break;
			}
		});
	}

	static void
	Window_call_note_event (Window* window, NoteEvent* event)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		each_capturing_view(window, View::CAPTURE_MIDI, [&](View* view)
		{
			NoteEvent e = event->dup();
			NoteEvent_set_captured(&e, true);
			View_call_note_event(view, &e);
		});

		if (!event->is_blocked())
			window->on_note(event);

		if (!event->is_blocked())
		{
			switch (event->action())
			{
				case NoteEvent::ON:  window->on_note_on(event);  break;
				case NoteEvent::OFF: window->on_note_off(event); break;
				default: break;
			}
		}

		if (!event->is_blocked() && window->self->focus)
			View_call_note_event(window->self->focus.get(), event);
	}

	static void
	Window_call_control_change_event (Window* window, ControlChangeEvent* event)
	{
		assert(window);

		if (!event)
			argument_error(__FILE__, __LINE__);

		each_capturing_view(window, View::CAPTURE_MIDI, [&](View* view)
		{
			ControlChangeEvent e = event->dup();
			ControlChangeEvent_set_captured(&e, true);
			View_call_control_change_event(view, &e);
		});

		if (!event->is_blocked())
			window->on_control_change(event);

		if (!event->is_blocked() && window->self->focus)
			View_call_control_change_event(window->self->focus.get(), event);
	}

	void
	Window_call_midi_event (Window* window, MIDIEvent* event)
	{
		if (!window) return;

		if (!event)
			argument_error(__FILE__, __LINE__);

		Application_guard([&]()
		{
			each_capturing_view(window, View::CAPTURE_MIDI, [&](View* view)
			{
				MIDIEvent e = event->dup();
				MIDIEvent_set_captured(&e, true);
				View_call_midi_event(view, &e);
			});

			if (!event->is_blocked())
				window->on_midi(event);

			if (!event->is_blocked() && window->self->focus)
				View_call_midi_event(window->self->focus.get(), event);

			if (!event->is_blocked())
			{
				NoteEvent note_e;
				if (MIDIEvent_to_note_event(&note_e, *event))
					Window_call_note_event(window, &note_e);

				ControlChangeEvent cc_e;
				if (MIDIEvent_to_control_change_event(&cc_e, *event))
					Window_call_control_change_event(window, &cc_e);
			}

			cleanup_captures(window);
		});
	}


	Window::Window ()
	:	self(Window_create_data())
	{
		Window_initialize(this);

		self->root.reset(create_root_view());
		self->root->set_name(VIEW_TAG_ROOT);
		View_set_window(self->root.get(), this);

		self->painter.canvas(0, 0, 1, 1, Window_get_pixel_density(*this));
	}

	Window::~Window ()
	{
		//close(true);
	}

	void
	Window::show ()
	{
		int new_count = self->hide_count - 1;
		if (new_count == 0)
		{
			Event e;
			on_show(&e);
			if (e.is_blocked()) return;
		}
		if (new_count <= 0)
			Window_show(this);

		self->hide_count = new_count;
	}

	void
	Window::hide ()
	{
		int new_count = self->hide_count + 1;
		if (new_count == 1)
		{
			Event e;
			on_hide(&e);
			if (e.is_blocked()) return;

			Window_hide(this);
		}

		self->hide_count = new_count;
	}

	bool
	Window::hidden () const
	{
		return self->hide_count > 0;
	}

	void
	Window::close (bool force)
	{
		if (!*this) return;

		Event e;
		on_close(&e);
		if (!force && e.is_blocked()) return;

		self->hovered_views.clear();

		View_set_window(self->root.get(), NULL);

		Window_close(this);
	}

	void
	Window::redraw ()
	{
		Xot::add_flag(&self->flags, Data::REDRAW);
	}

	Point
	Window::from_screen (const Point& point) const
	{
		return point - frame().position();
	}

	Point
	Window::to_screen (const Point& point) const
	{
		return point + frame().position();
	}

	bool
	Window::active () const
	{
		return Xot::has_flag(self->flags, Data::ACTIVE);
	}

	void
	Window::set_title (const char* title)
	{
		Window_set_title(this, title);
	}

	const char*
	Window::title () const
	{
		return Window_get_title(*this);
	}

	void
	Window::set_frame (coord x, coord y, coord width, coord height)
	{
		Window_set_frame(this, x, y, width, height);
	}

	void
	Window::set_frame (const Bounds& bounds)
	{
		set_frame(bounds.x, bounds.y, bounds.width, bounds.height);
	}

	Bounds
	Window::frame () const
	{
		return Window_get_frame(*this);
	}

	Bounds
	Window::bounds () const
	{
		return Window_get_bounds(*this);
	}

	void
	Window::set_menu (Menu* menu)
	{
		self->menu = menu;
		Window_set_menu(this, menu);
	}

	Menu*
	Window::menu ()
	{
		return self->menu.get();
	}

	const Menu*
	Window::menu () const
	{
		return const_cast<Window*>(this)->menu();
	}

	void
	Window::set_pointer_through_alpha (float alpha)
	{
		if (alpha < 0 || 1 < alpha)
			argument_error(__FILE__, __LINE__);

		if (alpha == self->pointer_through_alpha)
			return;

		self->pointer_through_alpha = alpha;
		apply_pointer_through(this);
	}

	float
	Window::pointer_through_alpha () const
	{
		return self->pointer_through_alpha;
	}

	static const uint PUBLIC_FLAGS = (Window::FLAG_LAST << 1) - 1;

	void
	Window::set_flags (uint flags)
	{
		flags &= PUBLIC_FLAGS;
		flags |= self->flags & ~PUBLIC_FLAGS;
		if (flags == self->flags)
			return;

		Window_set_flags(this, flags);
		self->flags = flags;

		apply_pointer_through(this);
	}

	uint
	Window::flags () const
	{
		return self->flags & PUBLIC_FLAGS;
	}

	void
	Window::add_flag (uint flags)
	{
		uint value = self->flags;
		Xot::add_flag(&value, flags);
		set_flags(value);
	}

	void
	Window::remove_flag (uint flags)
	{
		uint value = self->flags;
		Xot::remove_flag(&value, flags);
		set_flags(value);
	}

	bool
	Window::has_flag (uint flags) const
	{
		return Xot::has_flag(this->flags(), flags);
	}

	Screen
	Window::screen () const
	{
		return Window_get_screen(*this);
	}

	View*
	Window::root ()
	{
		return self->root.get();
	}

	const View*
	Window::root () const
	{
		return const_cast<Window*>(this)->root();
	}

	View*
	Window::focus ()
	{
		return self->focus.get();
	}

	const View*
	Window::focus () const
	{
		return const_cast<Window*>(this)->focus();
	}

	Painter*
	Window::painter ()
	{
		return &self->painter;
	}

	const Painter*
	Window::painter () const
	{
		return const_cast<Window*>(this)->painter();
	}

	void
	Window::on_show (Event* e)
	{
	}

	void
	Window::on_hide (Event* e)
	{
	}

	void
	Window::on_close (Event* e)
	{
	}

	void
	Window::on_activate (Event* e)
	{
	}

	void
	Window::on_deactivate (Event* e)
	{
	}

	void
	Window::on_update (UpdateEvent* e)
	{
	}

	void
	Window::on_draw (DrawEvent* e)
	{
	}

	void
	Window::on_move (FrameEvent* e)
	{
	}

	void
	Window::on_resize (FrameEvent* e)
	{
	}

	void
	Window::on_key (KeyEvent* e)
	{
	}

	void
	Window::on_key_down (KeyEvent* e)
	{
	}

	void
	Window::on_key_up (KeyEvent* e)
	{
	}

	void
	Window::on_text (TextEvent* e)
	{
	}

	void
	Window::on_text_preedit (TextEvent* e)
	{
	}

	void
	Window::on_text_commit (TextEvent* e)
	{
	}

	void
	Window::on_pointer (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_down (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_up (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_move (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_cancel (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_enter (PointerEvent* e)
	{
	}

	void
	Window::on_pointer_leave (PointerEvent* e)
	{
	}

	void
	Window::on_wheel (WheelEvent* e)
	{
	}

	void
	Window::on_file (FileEvent* e)
	{
	}

	void
	Window::on_file_open (FileEvent* e)
	{
	}

	void
	Window::on_file_save (FileEvent* e)
	{
	}

	void
	Window::on_midi (MIDIEvent* e)
	{
	}

	void
	Window::on_note (NoteEvent* e)
	{
	}

	void
	Window::on_note_on (NoteEvent* e)
	{
	}

	void
	Window::on_note_off (NoteEvent* e)
	{
	}

	void
	Window::on_control_change (ControlChangeEvent* e)
	{
	}

	Window::operator bool () const
	{
		return self && *self;
	}

	bool
	Window::operator ! () const
	{
		return !operator bool();
	}


}// Reflex
