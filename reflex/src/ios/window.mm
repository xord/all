// -*- objc -*-
#include "window.h"


#import <UIKit/UIKit.h>
#include "reflex/exception.h"
#include "screen.h"
#import "view_controller.h"


@interface ReflexViewController (Bind)
	- (void) bind: (Reflex::Window*) window;
@end


namespace Reflex
{


	WindowData&
	Window_get_data (Window* window)
	{
		if (!window)
			argument_error(__FILE__, __LINE__);

		return (WindowData&) *window->self;
	}

	const WindowData&
	Window_get_data (const Window* window)
	{
		return Window_get_data(const_cast<Window*>(window));
	}

	static ReflexViewController*
	get_vc (const Window* window)
	{
		ReflexViewController* p =
			Window_get_data(const_cast<Window*>(window)).view_controller;
		if (!p)
			invalid_state_error(__FILE__, __LINE__);

		return p;
	}


	Window::Data*
	Window_create_data ()
	{
		return new WindowData();
	}

	uint
	Window_default_flags ()
	{
		return
			Window::FLAG_RESIZABLE |
			Window::FLAG_PORTRAIT  |
			Window::FLAG_LANDSCAPE;
	}

	void
	Window_initialize (Window* window)
	{
		ReflexViewController* vc = ReflexViewController_get_create_fun()();
		if (!vc)
			reflex_error(__FILE__, __LINE__);

		[vc bind: window];
	}

	static UIWindow*
	get_window ()
	{
		UIApplication* app = UIApplication.sharedApplication;
		if (app.keyWindow)
			return app.keyWindow;
		else
		{
			UIWindow* win =
				[[UIWindow alloc] initWithFrame: UIScreen.mainScreen.bounds];
			[win makeKeyAndVisible];
			return win;
		}
	}

	void
	Window_show (Window* window)
	{
		UIWindow* win            = get_window();
		ReflexViewController* vc = get_vc(window);

		// shown already, as the root, pushed or presented, or by a show_fun
		// of the app, not to be shown again
		if (
			win.rootViewController == vc ||
			vc.parentViewController      ||
			vc.presentingViewController  ||
			vc.viewIfLoaded.window)
		{
			return;
		}

		if (!win.rootViewController)
			win.rootViewController = vc;
		else
			ReflexViewController_get_show_fun()(win.rootViewController, vc);
	}

	void
	Window_hide (Window* window)
	{
		not_implemented_error(__FILE__, __LINE__);
	}

	void
	Window_close (Window* window)
	{
	}

	void
	Window_set_title (Window* window, const char* title)
	{
		if (!title)
			argument_error(__FILE__, __LINE__);

		ReflexViewController* vc = get_vc(window);
		NSString* titleStr       = [NSString stringWithUTF8String: title];

		if ([titleStr isEqualToString: vc.title])
			return;

		vc.title = titleStr;
		[vc titleDidChange];
	}

	const char*
	Window_get_title (const Window& window)
	{
		return [get_vc(&window).title UTF8String];
	}

	void
	Window_set_frame (Window* window, coord x, coord y, coord width, coord height)
	{
		//not_implemented_error(__FILE__, __LINE__);
	}

	Bounds
	Window_get_frame (const Window& window)
	{
		UIView* view = get_vc(&window).reflexView;
		CGRect b     = UIEdgeInsetsInsetRect(view.bounds, view.safeAreaInsets);
		return Bounds(b.origin.x, b.origin.y, b.size.width, b.size.height);
	}

	Bounds
	Window_get_bounds (const Window& window)
	{
		UIView* view   = get_vc(&window).reflexView;
		CGSize s       = view.bounds.size;
		UIEdgeInsets i = view.safeAreaInsets;
		return Bounds(-i.left, -i.top, s.width, s.height);
	}

	Point
	Window_from_native_coord (const Window& window, CGPoint point)
	{
		UIView* view = get_vc(&window).reflexView;
		CGPoint p    = [view convertPoint: point fromView: nil];
		return Point(p.x, p.y) + Window_get_bounds(window).position();
	}

	void
	Window_set_menu (Window* window, Menu* menu)
	{
		not_implemented_error(__FILE__, __LINE__);
	}

	static UIScreen*
	get_screen (const Window& window)
	{
		UIWindow* w = get_vc(&window).view.window;
		if (@available(iOS 13.0, *))
			return w.windowScene.screen;
		else
			return w.screen;
	}

	Screen
	Window_get_screen (const Window& window)
	{
		Screen s;
		UIScreen* screen = get_screen(window);
		Screen_initialize(&s, screen ? screen : UIScreen.mainScreen);
		return s;
	}

	static UIInterfaceOrientationMask g_orientation_mask =
		UIInterfaceOrientationMaskAll;

	static UIInterfaceOrientation
	current_orientation (UIViewController* vc)
	{
		switch (UIDevice.currentDevice.orientation)
		{
			case UIDeviceOrientationPortrait:           return UIInterfaceOrientationPortrait;
			case UIDeviceOrientationLandscapeLeft:      return UIInterfaceOrientationLandscapeLeft;
			case UIDeviceOrientationLandscapeRight:     return UIInterfaceOrientationLandscapeRight;
			case UIDeviceOrientationPortraitUpsideDown: return UIInterfaceOrientationPortraitUpsideDown;
			default: return vc.preferredInterfaceOrientationForPresentation;
		}
	}

	static UIInterfaceOrientationMask
	to_mask (UIInterfaceOrientation orientation)
	{
		switch (orientation)
		{
			case UIInterfaceOrientationPortrait:           return UIInterfaceOrientationMaskPortrait;
			case UIInterfaceOrientationLandscapeLeft:      return UIInterfaceOrientationMaskLandscapeLeft;
			case UIInterfaceOrientationLandscapeRight:     return UIInterfaceOrientationMaskLandscapeRight;
			case UIInterfaceOrientationPortraitUpsideDown: return UIInterfaceOrientationMaskPortraitUpsideDown;
			default:                                       return 0;
		}
	}

	static UIInterfaceOrientation
	get_proper_orientation (UIViewController* vc, UIInterfaceOrientationMask mask)
	{
		UIInterfaceOrientation current = current_orientation(vc);
		if (to_mask(current)                             & mask) return current;
		if (UIInterfaceOrientationMaskPortrait           & mask) return UIInterfaceOrientationPortrait;
		if (UIInterfaceOrientationMaskLandscapeLeft      & mask) return UIInterfaceOrientationLandscapeLeft;
		if (UIInterfaceOrientationMaskLandscapeRight     & mask) return UIInterfaceOrientationLandscapeRight;
		if (UIInterfaceOrientationMaskPortraitUpsideDown & mask) return UIInterfaceOrientationPortraitUpsideDown;
		return UIInterfaceOrientationPortrait;
	}

	static void
	update_orientation_mask (UIViewController* vc, UIInterfaceOrientationMask mask)
	{
		if (!vc) return;

		if (@available(iOS 16.0, *))
			[vc setNeedsUpdateOfSupportedInterfaceOrientations];
		else
		{
			[UIDevice.currentDevice
				setValue: [NSNumber numberWithInteger: get_proper_orientation(vc, mask)]
				forKey:   @"orientation"];
			[UIViewController attemptRotationToDeviceOrientation];
		}
	}

	static void
	set_orientation_mask (UIViewController* vc, UIInterfaceOrientationMask mask)
	{
		if (mask == g_orientation_mask) return;

		g_orientation_mask = mask;
		update_orientation_mask(vc, mask);
	}

	static UIInterfaceOrientationMask
	flags_to_orientation_mask (uint flags)
	{
		UIInterfaceOrientationMask mask = 0;

		if (flags & Window::FLAG_PORTRAIT)
		{
			mask |=
				UIInterfaceOrientationMaskPortrait |
				UIInterfaceOrientationPortraitUpsideDown;
		}

		if (flags & Window::FLAG_LANDSCAPE)
			mask |= UIInterfaceOrientationMaskLandscape;

		return mask != 0 ? mask : UIInterfaceOrientationMaskAll;
	}

	void
	Window_set_flags (Window* window, uint flags)
	{
		if (Xot::has_flag(flags, Window::FLAG_CLOSABLE))
			argument_error(__FILE__, __LINE__, "FLAG_CLOSABLE is not supported");

		if (Xot::has_flag(flags, Window::FLAG_MINIMIZABLE))
			argument_error(__FILE__, __LINE__, "FLAG_MINIMIZABLE is not supported");

		if (Xot::has_flag(flags, Window::FLAG_TITLEBAR_BUTTONS))
			argument_error(__FILE__, __LINE__, "FLAG_TITLEBAR_BUTTONS is not supported");

		if (Xot::has_flag(flags, Window::FLAG_TITLEBAR_BACKGROUND))
			argument_error(__FILE__, __LINE__, "FLAG_TITLEBAR_BACKGROUND is not supported");

		if (Xot::has_flag(flags, Window::FLAG_UNLISTED))
			argument_error(__FILE__, __LINE__, "FLAG_UNLISTED is not supported");

		if (Xot::has_flag(flags, Window::FLAG_SHADOW))
			argument_error(__FILE__, __LINE__, "FLAG_SHADOW is not supported");

		if (Xot::has_flag(flags, Window::FLAG_TRANSPARENT))
			argument_error(__FILE__, __LINE__, "FLAG_TRANSPARENT is not supported");

		if (Xot::has_flag(flags, Window::FLAG_ALWAYS_ON_TOP))
			argument_error(__FILE__, __LINE__, "FLAG_ALWAYS_ON_TOP is not supported");

		if (Xot::has_flag(flags, Window::FLAG_ALWAYS_ON_BOTTOM))
			argument_error(__FILE__, __LINE__, "FLAG_ALWAYS_ON_BOTTOM is not supported");

		if (Xot::has_flag(flags, Window::FLAG_POINTER_THROUGH))
			argument_error(__FILE__, __LINE__, "FLAG_POINTER_THROUGH is not supported");

		set_orientation_mask(
			get_vc(window),
			flags_to_orientation_mask(flags & (Window::FLAG_PORTRAIT | Window::FLAG_LANDSCAPE)));
	}

	float
	Window_get_pixel_density (const Window& window)
	{
		return UIScreen.mainScreen.nativeScale;
	}

	void
	Window_set_pointer_through (Window* window, bool through)
	{
	}

	bool
	Window_is_pointer_over_and_uncovered (Point* position, const Window& window)
	{
		return false;
	}


}// Reflex
