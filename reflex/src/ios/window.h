// -*- c++ -*-
#pragma once
#ifndef __REFLEX_SRC_IOS_WINDOW_H__
#define __REFLEX_SRC_IOS_WINDOW_H__


#import <CoreGraphics/CGGeometry.h>
#include "../window.h"


@class ReflexViewController;


namespace Reflex
{


	struct WindowData : public Window::Data
	{

		ReflexViewController* view_controller = nil;

		bool is_valid () const
		{
			return view_controller;
		}

	};// WindowData


	      WindowData& Window_get_data (Window* window);

	const WindowData& Window_get_data (const Window* window);

	Point Window_from_native_coord (const Window& window, CGPoint point);


}// Reflex


#endif//EOH
