// -*- c++ -*-
#pragma once
#ifndef __REFLEX_SRC_OSX_EVENT_H__
#define __REFLEX_SRC_OSX_EVENT_H__


#import <AppKit/NSEvent.h>
#include "../event.h"


namespace Reflex
{


	class Window;


	class NativeKeyEvent : public KeyEvent
	{

		public:

			NativeKeyEvent (NSEvent* event, Action action, int repeat = 0);

	};// NativeKeyEvent


	class NativeFlagKeyEvent : public KeyEvent
	{

		public:

			NativeFlagKeyEvent (NSEvent* event);

	};// NativeFlagKeyEvent


	class NativeTextEvent : public TextEvent
	{

		public:

			NativeTextEvent (Action action, NSString* text, NSRange selection);

	};// NativeTextEvent


	class NativePointerEvent : public PointerEvent
	{

		public:

			NativePointerEvent (
				const Window& window, NSEvent* event, Pointer::Action action);

	};// NativePointerEvent


	class NativeWheelEvent : public WheelEvent
	{

		public:

			NativeWheelEvent (const Window& window, NSEvent* event);

	};// NativeWheelEvent


}// Reflex


#endif//EOH
