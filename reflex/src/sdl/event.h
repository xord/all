// -*- c++ -*-
#pragma once
#ifndef __REFLEX_SRC_SDL_EVENT_H__
#define __REFLEX_SRC_SDL_EVENT_H__


#include <SDL.h>
#include "../event.h"


namespace Reflex
{


	class Window;


	class NativeKeyEvent : public KeyEvent
	{

		public:

			NativeKeyEvent (const SDL_KeyboardEvent& event, Action action);

	};// NativeKeyEvent


	class NativeTextEvent : public TextEvent
	{

		public:

			NativeTextEvent (const char* text, int selection_offset, int selection_size);

			NativeTextEvent (const SDL_TextInputEvent& event);

	};// NativeTextEvent


	class NativePointerEvent : public PointerEvent
	{

		public:

			NativePointerEvent (
				const Window& window, const SDL_MouseButtonEvent& event,
				Pointer::Action action);

			NativePointerEvent (
				const Window& window, const SDL_MouseMotionEvent& event);

			NativePointerEvent (
				const Window& window, const SDL_TouchFingerEvent& event,
				Pointer::Action action);

			NativePointerEvent (
				const Window& window, Pointer::Action action);

	};// NativePointerEvent


	class NativeWheelEvent : public WheelEvent
	{

		public:

			NativeWheelEvent (
				const Window& window, const SDL_MouseWheelEvent& event);

	};// NativeWheelEvent


}// Reflex


#endif//EOH
