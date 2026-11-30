#ifndef _sixbuttonui_SixButtonUI_h
#define _sixbuttonui_SixButtonUI_h


#include <Eventuino.h>
#include <eventuino/Button.h>
#include <eventuino/Timer.h>
#include "hal/FlashStr.h"
#include "sixbuttonui/ComboBoxElement.h"
#include "sixbuttonui/NavigationConfig.h"
#include "sixbuttonui/SelectorElement.h"
#include "sixbuttonui/SubMenuElement.h"
#include "sixbuttonui/TextInputElement.h"
#include "sixbuttonui/UIElement.h"
#include "sixbuttonui/ViewModel.h"
#include "sixbuttonui/Widget.h"
#include "sixbuttonui/WizardElement.h"
#include "sixbuttonui/PopupWidget.h"

#if defined(SIXBUTTONUI_ENABLE_MCP)
#include "mcp/Mcp.h"
#endif

using namespace eventuino;

class SixButtonUI: public EventSource {

  public:
    typedef void (*RenderFunction)(ViewModel viewModel);
    SixButtonUI(uint8_t upButtonPin, uint8_t downButtonPin, uint8_t leftButtonPin,
                uint8_t rightButtonPin, uint8_t menuBackButtonPin, uint8_t enterSelectButtonPin,
                RenderFunction renderFunction, NavigationConfig* navConfig);
    ~SixButtonUI() = default;

    // Tells SixButtonUI to switch to a different element in the nav config
    void setNext(UIElement* element);
    void setNext(uint8_t id);

    // If the widget's onEnter function doesn't define what UI element to load next,
    // the default behavior is to load the parent element, or if the parent is the root,
    // reload the current element
    void setNextDefault();

    // Stay on the same widget and don't clear the model
    void unsetNext();

    // Reload the current widget, refreshing the model
    void reload();

    // Shows the current screen again after state it shows changed outside the UI, e.g.
    // in an event handler. On the next poll(), a refreshable element (see
    // UIElementBase::setRefreshable()) is rebuilt from its model function and drawn. Any
    // other element is left as it is, so text being entered isn't lost. While a popup is
    // shown, the refresh waits until it's dismissed. Safe to call from an onEnter
    // function.
    void refresh();

    // In standard use cases, SixButtonUI provides the state object when it is needed. Getting
    // it directly is useful for advanced customization. Make sure you know what you're doing!
    void* getState() { return _state; };

    // Show a message to the user. Depending on the type, the message may be dismissed by the
    // user, or automatically dismissed after a timeout. The FATAL option is not cancellable,
    // requiring a reset of the system to make SixButtonUI responsive again. Called from an
    // onEnter function, the popup shows when it returns; called from anywhere else, such as
    // an event handler, it shows on the next poll(). dismissPopup() works the same way.
    void showPopup(PopupWidget::Type type, const FlashStr* message);
    void showPopup(PopupWidget::Type type, uint16_t duration, const FlashStr* message);
    void showPopup(PopupWidget::Type type, const char* message, bool allocate = true);
    void showPopup(PopupWidget::Type type, uint16_t duration, const char* message, bool allocate = true);
    void showPopupRaw(PopupWidget::Type type, uint16_t duration, const char* message, bool isPmem, bool allocate);

    // Shows a FATAL popup and draws it at once, rather than on the next poll(). For
    // errors raised outside SixButtonUI's own button handling, e.g. by another part
    // of the system that may stop running right after.
    void showErrorPopup(const FlashStr* message);
    void showErrorPopup(const char* message, bool allocate = true);
    void dismissPopup();

    // For an onEnter function that blocks while it works, e.g. while it saves:
    // draws message at once, as a POPUP view model that isn't cancelable, so the
    // screen Enter was pressed on doesn't stay up. Call it only once the function
    // knows it will do the slow work. The render after onEnter replaces it.
    // Params:
    //   message - the message
    //   pmem    - true if message is in flash
    void showMessage(const char* message, bool pmem = false);
    void showMessage(const FlashStr* message);

    // For the render function: mirrors what it draws to the SIXBUTTONUI_ENABLE_MCP
    // protocol, so an agent sees the display as drawn, not just the view model. Call
    // mcpSetCursor() wherever the render function moves the display's cursor, and
    // mcpPrint() for each character it draws, after it's cut to fit. Drawing starts
    // at column 0, row 0 of a blank display, so the render function must clear and
    // redraw the whole display each time, and must not write to the serial port
    // while it draws: that would land inside the protocol line. Calls outside the
    // render function are ignored, and without SIXBUTTONUI_ENABLE_MCP both do nothing.
    static void mcpSetCursor(uint8_t col, uint8_t row);
    static void mcpPrint(char c);

    // Required by EventSource
    void setup() override;
    void poll(void* state = nullptr) override;

  private:
    Button _down;
    Button _up;
    Button _left;
    Button _right;
    Button _menuBack;
    Button _selectEnter;
    Timer14Bit _timer;
    NavigationConfig* _nav;
    RenderFunction _renderFunction;

    // When menu/back button is pressed, return to the parent node in the 
    // nav config. If the parent is the NavigationConfig object itself, 
    // switch to the next child instead.
    void menuBack();
    bool _menuBackDisabled = false;

    // Find an element by its id
    UIElement* findElementById(uint8_t id);
    UIElement* findElementByIdRecursive(UIElement* element, uint8_t id);

    // The nav config may contain multiple root elements,
    // so this keeps track of which one we're on
    uint8_t _rootElementIdx;

    // The config and widget currently being displayed.
    UIElement* _currConfig;
    UIElement* _oldCurrConfig = nullptr;
    Widget* _currWidget = nullptr;

    // Destroy and reload the widget and its state on the next render cycle
    bool _forceReloadWidget = false;

    // refresh() was called, and the next poll() hasn't handled it yet
    bool _refreshPending = false;

    // A popup was shown or dismissed and hasn't been rendered since
    bool _renderPending = false;

    // The state object and SixButtonUI itself are stored to be made 
    // available to the widget model for use in button event handlers.
    void* _state = nullptr;
    static SixButtonUI* UI(void* widgetModel);

    // Render-cycle functions
    void render();

    // Hands a view model to the render function, and with
    // SIXBUTTONUI_ENABLE_MCP, sends it and what's drawn over the MCP
    // protocol.
    // Params:
    //   vm - the view model, which the render function takes
    void draw(ViewModel&& vm);

    void clearHandlers();
    void maybeInitWidget();
    Widget* newForType(UIElement::Type type);

#if defined(SIXBUTTONUI_ENABLE_MCP)
    Mcp::LineParser _mcpParser;
    Button* buttonForCode(Mcp::Code code);
    void _mcpDispatch(Mcp::Code code);
#endif

    // Allow the test helper to access the widget model and mimic
    // pressing buttons.
    WidgetModel* widgetModel();
    friend class SixButtonUITestHelper;

};

// AVR linker symbols for heap tracking (must be declared outside namespace)
#if defined(DEBUG)
extern char __heap_start, *__brkval;
#endif

namespace sixbuttonui {

  inline SelectorElement*  selector()   { return new SelectorElement();   };
  inline SelectorElement*  selector(uint8_t id) { return new SelectorElement(id); };
  inline SubMenuElement*   subMenu()    { return new SubMenuElement();    };
  inline SubMenuElement*   subMenu(uint8_t id) { return new SubMenuElement(id); };
  inline TextInputElement* textInput()  { return new TextInputElement();  };
  inline TextInputElement* textInput(uint8_t id) { return new TextInputElement(id); };
  inline ComboBoxElement*  comboBox()   { return new ComboBoxElement();   };
  inline ComboBoxElement*  comboBox(uint8_t id) { return new ComboBoxElement(id); };
  inline WizardElement*    wizard()     { return new WizardElement();     };
  inline WizardElement*    wizard(uint8_t id) { return new WizardElement(id); };

#if defined(DEBUG_6BUI_MEM)
  // Free memory debugging function
  // Uses AVR-specific heap variables to calculate available RAM
  inline int freeMemory() {
    char top;
    if (__brkval == 0) {
      return &top - &__heap_start;
    } else {
      return &top - __brkval;
    }
  };
#endif
};


#endif