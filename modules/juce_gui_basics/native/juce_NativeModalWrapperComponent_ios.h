/*
  ==============================================================================

   This file is part of the JUCE framework.
   Copyright (c) Raw Material Software Limited

   JUCE is an open source framework subject to commercial or open source
   licensing.

   By downloading, installing, or using the JUCE framework, or combining the
   JUCE framework with any other source code, object code, content or any other
   copyrightable work, you agree to the terms of the JUCE End User Licence
   Agreement, and all incorporated terms including the JUCE Privacy Policy and
   the JUCE Website Terms of Service, as applicable, which will bind you. If you
   do not agree to the terms of these agreements, we will not license the JUCE
   framework to you, and you must discontinue the installation or download
   process and cease use of the JUCE framework.

   JUCE End User Licence Agreement: https://juce.com/legal/juce-9-licence/
   JUCE Privacy Policy: https://juce.com/juce-privacy-policy
   JUCE Website Terms of Service: https://juce.com/juce-website-terms-of-service/

   Or:

   You may also use this code under the terms of the AGPLv3:
   https://www.gnu.org/licenses/agpl-3.0.en.html

   THE JUCE FRAMEWORK IS PROVIDED "AS IS" WITHOUT ANY WARRANTY, AND ALL
   WARRANTIES, WHETHER EXPRESSED OR IMPLIED, INCLUDING WARRANTY OF
   MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE, ARE DISCLAIMED.

  ==============================================================================
*/

namespace juce::detail
{

/**
    Sets up a native control to be hosted on top of a JUCE component.
*/
class NativeModalWrapperComponent : public Component
{
public:
    void parentHierarchyChanged() final
    {
        auto* newPeer = dynamic_cast<UIViewComponentPeer*> (getPeer());

        if (std::exchange (peer, newPeer) == newPeer)
            return;

        if (peer == nullptr)
            return;

        if (isIPad())
        {
            getViewController().preferredContentSize = peer->view.frame.size;

            if (auto* popoverController = getViewController().popoverPresentationController)
            {
                popoverController.sourceView = peer->view;
                popoverController.sourceRect = getAnchorRect().value_or (CGRectMake (0.0f, (float) getHeight() - 10.0f, (float) getWidth(), 10.0f));
                popoverController.canOverlapSourceViewRect = anchor == nullptr;
                popoverController.delegate = popoverDelegate.get();
            }
        }

        if (auto* parentController = peer->controller)
            [parentController showViewController: getViewController() sender: parentController];

        peer->toFront (false);
    }

    /*  On an iPad, the control is a popover, which points at the anchor. It has to be known
        before the popover is presented: one that is moved later can keep part of its old layout.
    */
    void displayNativeWindowModally (Component* parent, Component* anchorIn = nullptr)
    {
        anchor = anchorIn;

        setOpaque (false);

        if (parent != nullptr)
        {
            [getViewController() setModalPresentationStyle: UIModalPresentationPageSheet];

            setBounds (parent->getLocalBounds());

            setAlwaysOnTop (true);
            parent->addAndMakeVisible (this);
        }
        else
        {
            if (SystemStats::isRunningInAppExtensionSandbox())
            {
                // Opening a native top-level window in an AUv3 is not allowed (sandboxing). You need to specify a
                // parent component (for example your editor) to parent the native file chooser window. To do this
                // specify a parent component in the FileChooser's constructor!
                jassertfalse;
                return;
            }

            auto chooserBounds = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.getLargestIntegerWithin();
            setBounds (chooserBounds);

            setAlwaysOnTop (true);
            setVisible (true);
            addToDesktop (0);
        }
    }

private:
    virtual UIViewController* getViewController() const = 0;

    static bool isIPad()
    {
        return [UIDevice currentDevice].userInterfaceIdiom == UIUserInterfaceIdiomPad;
    }

    std::optional<CGRect> getAnchorRect() const
    {
        if (anchor == nullptr || peer == nullptr || anchor->getPeer() != peer)
            return {};

        return makeCGRect (peer->getComponent().getLocalArea (anchor, anchor->getLocalBounds()));
    }

    struct PopoverDelegateClass : public ObjCClass<NSObject<UIPopoverPresentationControllerDelegate>>
    {
        PopoverDelegateClass()
            : ObjCClass ("PopoverDelegateClass_")
        {
            addIvar<NativeModalWrapperComponent*> ("owner");

            addMethod (@selector (popoverPresentationController:willRepositionPopoverToRect:inView:), [] (id self, SEL, UIPopoverPresentationController*, CGRect* rect, UIView** view)
            {
                if (auto* owner = getIvar<NativeModalWrapperComponent*> (self, "owner"))
                {
                    if (const auto anchorRect = owner->getAnchorRect())
                    {
                        *rect = *anchorRect;
                        return;
                    }
                }

                const auto viewBounds = (*view).bounds;

                rect->origin.x = 0.f;
                rect->origin.y = viewBounds.size.height - 10.f;
                rect->size.width = viewBounds.size.width;
                rect->size.height = 10.f;
            });

            registerClass();
        }
    };

    UIViewComponentPeer* peer = nullptr;
    SafePointer<Component> anchor;
    NSUniquePtr<NSObject<UIPopoverPresentationControllerDelegate>> popoverDelegate { [this]
    {
        static PopoverDelegateClass cls;
        auto* delegate = cls.createInstance();
        object_setInstanceVariable (delegate, "owner", this);
        return delegate;
    }() };
};

} // namespace juce::detail
