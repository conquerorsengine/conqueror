// Godot StatusIndicator, macOS: an NSStatusItem in the menu bar (icon, tooltip, visibility, an NSMenu on right click). Like
// Godot's macOS implementation the button sends the action on mouse down. Built only on macOS (iOS has no menu bar); ARC on
// (-fobjc-arc)
#include "Scene/StatusIndicatorMac.h"

#import <AppKit/AppKit.h>

#include <algorithm>
#include <cmath>

@class CQStatusIndicatorTarget;

namespace Conqueror::StatusIndicatorMac
{
    struct Item
    {
        NSStatusItem* Status = nil;
        NSMenu* Menu = nil;                      // otherwise a right click gives only "pressed"
        CQStatusIndicatorTarget* Target = nil;   // the target of the button and the menu items (they hold the target weakly)
        std::vector<Event> Events;
        int SyntheticButton = 0;                 // the automation's performClick: the mouse button from here, not from the event
    };
}

namespace SIM = Conqueror::StatusIndicatorMac;

namespace
{
    NSString* Text(const std::string& s)
    {
        NSString* text = [NSString stringWithUTF8String:s.c_str()];
        return text ? text : @"";
    }

    // Mouse position: from Cocoa's bottom-left origin to GLFW's desktop points (top-left origin, the screen
    // with the menu bar)
    void MousePosition(SIM::Event& e)
    {
        const NSPoint p = [NSEvent mouseLocation];
        NSScreen* primary = [NSScreen screens].firstObject;
        const CGFloat top = primary ? NSMaxY(primary.frame) : 0.0;
        e.X = (int)std::lround(p.x);
        e.Y = (int)std::lround(top - p.y);
    }
}

@interface CQStatusIndicatorTarget : NSObject
@property(nonatomic, assign) SIM::Item* owner;
- (void)clicked:(id)sender;
- (void)menuItemChosen:(NSMenuItem*)sender;
@end

@implementation CQStatusIndicatorTarget

- (void)clicked:(id)sender
{
    (void)sender;
    SIM::Item* item = self.owner;
    if (!item)
        return;
    int button = item->SyntheticButton;
    if (!button)
    {
        button = 1;   // Like Godot: left if the event is not a mouse event (e.g. pressed through accessibility)
        NSEvent* event = [NSApp currentEvent];
        if (event)
        {
            switch (event.type)
            {
                case NSEventTypeRightMouseDown:
                case NSEventTypeRightMouseUp:
                    button = 2;
                    break;
                case NSEventTypeOtherMouseDown:
                case NSEventTypeOtherMouseUp:
                    button = event.buttonNumber == 2 ? 3 : 0;   // the side buttons are not in the Linux / Windows tray either
                    break;
                case NSEventTypeLeftMouseDown:
                case NSEventTypeLeftMouseUp:
                    if (event.modifierFlags & NSEventModifierFlagControl)
                        button = 2;   // Ctrl+click is a right click on macOS
                    break;
                default:
                    break;
            }
        }
    }
    if (!button)
        return;
    SIM::Event e;
    e.Button = button;
    MousePosition(e);
    item->Events.push_back(e);
    // Right click: the menu below the button (as on Windows; the choice comes through menuItemChosen). The automation's click
    // does not open a modal menu
    if (button == 2 && item->Menu && !item->SyntheticButton)
    {
        NSStatusBarButton* view = item->Status.button;
        [item->Menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0.0, NSHeight(view.bounds) + 4.0) inView:view];
    }
}

- (void)menuItemChosen:(NSMenuItem*)sender
{
    SIM::Item* item = self.owner;
    if (!item)
        return;
    SIM::Event e;
    e.Kind = 1;
    e.Index = (int)sender.tag;
    item->Events.push_back(e);
}

@end

namespace Conqueror::StatusIndicatorMac
{
    bool IsMainThread()
    {
        return [NSThread isMainThread];
    }

    Item* Create()
    {
        [NSApplication sharedApplication];   // GLFW already opens it; the menu bar connection wants the application object
        NSStatusItem* status = [[NSStatusBar systemStatusBar] statusItemWithLength:NSSquareStatusItemLength];
        if (!status)
            return nullptr;
        auto* item = new Item();
        item->Status = status;
        item->Target = [[CQStatusIndicatorTarget alloc] init];
        item->Target.owner = item;
        NSStatusBarButton* button = status.button;
        button.imagePosition = NSImageOnly;
        button.imageScaling = NSImageScaleProportionallyUpOrDown;
        button.target = item->Target;
        button.action = @selector(clicked:);
        [button sendActionOn:NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown];
        return item;
    }

    void Destroy(Item* item)
    {
        if (!item)
            return;
        auto destroy = ^{
            item->Target.owner = nullptr;
            if (item->Status)
            {
                item->Status.button.target = nil;
                [[NSStatusBar systemStatusBar] removeStatusItem:item->Status];
            }
            delete item;   // ARC: the item, the menu and the target are released
        };
        if ([NSThread isMainThread])
            destroy();
        else
            dispatch_async(dispatch_get_main_queue(), destroy);   // Only the main thread touches AppKit objects
    }

    void SetTooltip(Item* item, const std::string& tooltip)
    {
        if (item)
            item->Status.button.toolTip = tooltip.empty() ? nil : Text(tooltip);
    }

    void SetVisible(Item* item, bool visible)
    {
        // The visibility is always given explicitly: AppKit writes a hidden item into the user defaults, and it would come hidden
        // on the next launch too
        if (item)
            [item->Status setVisible:visible ? YES : NO];
    }

    void SetIcon(Item* item, const unsigned char* rgba, int width, int height)
    {
        if (!item)
            return;
        NSImage* image = nil;
        NSBitmapImageRep* rep = nil;
        if (rgba && width > 0 && height > 0)
            rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:width pixelsHigh:height bitsPerSample:8
                                                     samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
                                                         bytesPerRow:width * 4 bitsPerPixel:32];
        if (rep)
        {
            // The NSBitmapImageRep default is premultiplied alpha (like Godot's macOS icon)
            unsigned char* dst = rep.bitmapData;
            const NSInteger stride = rep.bytesPerRow;
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                {
                    const unsigned char* s = rgba + ((size_t)y * width + x) * 4;
                    unsigned char* d = dst + y * stride + x * 4;
                    const unsigned a = s[3];
                    d[0] = (unsigned char)(s[0] * a / 255);
                    d[1] = (unsigned char)(s[1] * a / 255);
                    d[2] = (unsigned char)(s[2] * a / 255);
                    d[3] = (unsigned char)a;
                }
            // The menu bar is ~22 pt: the icon fits in 18 pt, the pixels are kept for sharpness on a
            // Retina display
            const CGFloat side = 18.0, longest = (CGFloat)std::max(width, height);
            const NSSize size = NSMakeSize(side * width / longest, side * height / longest);
            rep.size = size;
            image = [[NSImage alloc] initWithSize:size];
            [image addRepresentation:rep];
        }
        item->Status.button.image = image;
    }

    void SetMenu(Item* item, const std::vector<std::string>& labels)
    {
        if (!item)
            return;
        if (labels.empty())
        {
            item->Menu = nil;
            return;
        }
        NSMenu* menu = [[NSMenu alloc] initWithTitle:@""];
        menu.autoenablesItems = NO;
        for (size_t i = 0; i < labels.size(); ++i)
        {
            if (labels[i] == "-")
            {
                [menu addItem:[NSMenuItem separatorItem]];
                continue;
            }
            NSMenuItem* entry = [[NSMenuItem alloc] initWithTitle:Text(labels[i]) action:@selector(menuItemChosen:) keyEquivalent:@""];
            entry.target = item->Target;
            entry.tag = (NSInteger)i;   // The order including the separators, like Linux / Windows
            [menu addItem:entry];
        }
        item->Menu = menu;
    }

    bool InStatusBar(Item* item)
    {
        if (!item || !item->Status || ![item->Status isVisible])
            return false;
        NSWindow* window = item->Status.button.window;
        return window != nil && [window isVisible];
    }

    std::vector<Event> TakeEvents(Item* item)
    {
        std::vector<Event> events;
        if (item)
            events.swap(item->Events);
        return events;
    }

    bool Click(Item* item, int button)
    {
        if (!item || !item->Status.button)
            return false;
        item->SyntheticButton = button;
        [item->Status.button performClick:nil];
        item->SyntheticButton = 0;
        return true;
    }

    bool ChooseMenuItem(Item* item, int index)
    {
        if (!item || !item->Menu || index < 0 || index >= item->Menu.numberOfItems)
            return false;
        [item->Menu performActionForItemAtIndex:index];
        return true;
    }

    State Read(Item* item)
    {
        State s;
        if (!item || !item->Status)
            return s;
        NSStatusBarButton* button = item->Status.button;
        const char* tip = button.toolTip.UTF8String;
        s.Tooltip = tip ? tip : "";
        s.Visible = [item->Status isVisible];
        NSWindow* window = button.window;
        s.Window = !window ? "none" : [window isVisible] ? "shown" : "hidden";
        s.InStatusBar = InStatusBar(item);
        NSImageRep* rep = button.image.representations.firstObject;
        s.IconPixels = rep ? (int)rep.pixelsWide : 0;
        s.MenuItems = item->Menu ? (int)item->Menu.numberOfItems : 0;
        return s;
    }
}
