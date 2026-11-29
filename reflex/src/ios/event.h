// -*- c++ -*-
#pragma once
#ifndef __REFLEX_SRC_IOS_EVENT_H__
#define __REFLEX_SRC_IOS_EVENT_H__


#import <UIKit/UIKit.h>
#include "../event.h"


namespace Reflex
{


	class Window;


	class NativeKeyEvent : public KeyEvent
	{

		public:

			NativeKeyEvent (UIPress* press, Action action, int repeat = 0)
				API_AVAILABLE(ios(13.4));

	};// NativeKeyEvent


	class NativePointerEvent : public PointerEvent
	{

		public:

			NativePointerEvent (
				const Window& window, UIHoverGestureRecognizer* recognizer,
				NSSet* touches, UIEvent* event);

			NativePointerEvent (
				const Window& window, UIHoverGestureRecognizer* recognizer,
				Pointer::Action action, bool pen);

	};// NativePointerEvent


	class NativeWheelEvent : public WheelEvent
	{

		public:

			NativeWheelEvent (
				const Window& window, UIPanGestureRecognizer* recognizer,
				CGPoint position);

	};// NativeWheelEvent


}// Reflex


#endif//EOH
