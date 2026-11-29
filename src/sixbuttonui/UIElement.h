#ifndef _sixbuttonui_UIElement_h
#define _sixbuttonui_UIElement_h


#include <stdint.h>
#include "../hal/FlashStr.h"

/*
 * Base type for any node in the SixButtonUI navigation tree. Cannot be instantiated
 * directly. Use the convenience functions in the sixbuttonui namespace to instantiate
 * concrete subtypes.
 * 
 * The char arrays for 'title', 'instruction', and 'footer' are expected not to change
 * once initialized, so no memory management is performed for them.
 */
class UIElement {
  public:  
    enum Type : uint8_t {
      UNDEFINED,
      ROOT,          // MENU button toggles thru top-level UI elements
      SELECTOR,      // UP/DOWN thru options, ENTER selects, MENU goes back, LEFT/RIGHT non-functional
      SUB_MENU,      // Like SELECTOR, but options are child menu elements, LEFT/RIGHT non-functional
      TEXT_INPUT,    // UP/DOWN select character, LEFT/RIGHT move cursor, ENTER and BACK function as expected
      COMBO_BOX,     // Like TEXT_INPUT, but UP/DOWN/LEFT/RIGHT move char by char through a trie of the options
      WIZARD,        // Like SELECTOR, but LEFT/RIGHT move thru series of SELECTORS
      POPUP          // A temporary message element
    };
    const uint8_t id; // Optional unique identifier for the element used in setNext()
    const UIElement::Type type;
    UIElement* getParent() const;
    uint8_t getChildCount() const;
    UIElement* getChild(uint8_t index) const;
    uint8_t getChildIndex(UIElement* child) const;

    const char* getTitle() const { return _title; };
    bool isTitlePmem() const { return _isTitlePmem; };

    const char* getInstruction() const { return _instruction; };
    bool isInstructionPmem() const { return _isInstructionPmem; };

    const char* getFooter() const { return _footer; };
    bool isFooterPmem() const { return _isFooterPmem; };

    bool isHidden() const { return _isHidden; };
    bool hasId() const { return _hasId; };

    // Whether SixButtonUI::refresh() reloads this element if it's the
    // current element (see isRefreshable(bool)).
    bool isRefreshable() const { return _isRefreshable; };

    // Make the class pure virtual
    virtual ~UIElement() = 0;

    // Allow moving
    UIElement(UIElement&& other) noexcept;
    // But not copying
    UIElement(const UIElement&) = delete;
    UIElement& operator=(const UIElement&) = delete;

  protected:
    UIElement(UIElement::Type type): id(0), type(type), _hasId(false) {};
    UIElement(UIElement::Type type, uint8_t id): id(id), type(type), _hasId(true) {};
    void setParent(UIElement* parent);
    UIElement** _children = nullptr;
    uint8_t _numChildren = 0;
    const char* _title = nullptr;
    const char* _instruction = nullptr;
    const char* _footer = nullptr;
    bool _isTitlePmem = false;
    bool _isInstructionPmem = false;
    bool _isFooterPmem = false;

  private:
    UIElement() = delete;
    UIElement(UIElement &t) = delete;
    UIElement* _parent = nullptr;
    const bool _hasId = false;
    bool _isHidden = false; // If true, can only be accessed via goTo()
    bool _isRefreshable = false;

    // Grant friend access to all UIElementBase specializations
    template <typename DerivedElement>
    friend class UIElementBase;
};
// Destructor impl required despite being virtual
inline UIElement::~UIElement() {};

/*
 * Additional pieces of the base UIElement class that need to be
 * templated so the API returns the right subtype for method-chaining
 */
template <typename DerivedElement>
class UIElementBase: public UIElement {

  public:
    // Make the class pure virtual
    virtual ~UIElementBase() = 0;

    // Allow moving
    UIElementBase(UIElementBase&& other) noexcept : UIElement(static_cast<UIElement&&>(other)) {}
    // But not copying
    UIElementBase(const UIElementBase&) = delete;
    UIElementBase& operator=(const UIElementBase&) = delete;

    DerivedElement* withTitle(const char* title, bool pmem = false);
    DerivedElement* withTitle(const FlashStr* title);
    DerivedElement* withInstruction(const char* instruction, bool pmem = false);
    DerivedElement* withInstruction(const FlashStr* instruction);
    DerivedElement* withFooter(const char* footer, bool pmem = false);
    DerivedElement* withFooter(const FlashStr* footer);
    DerivedElement* setHidden(bool hidden);

    // Marks an element whose model shows state that changes outside the UI,
    // such as an active selection the system changes. SixButtonUI::refresh()
    // reloads the current element from its model function if it's
    // refreshable, and leaves any other element as it is. Reloading
    // recreates the widget, which also resets its cursor, a wizard's step
    // and anything entered on it, so don't mark elements that take text.
    // Elements aren't refreshable by default.
    DerivedElement* isRefreshable(bool refreshable);
    using UIElement::isRefreshable;

    template <typename... Args>
    DerivedElement* withSubNodes(UIElement* subNode, Args... moreSubNodes);
    DerivedElement* withSubNodes() { return static_cast<DerivedElement*>(this); };

  protected:
    UIElementBase(const UIElement::Type type): UIElement(type) {};
    UIElementBase(const UIElement::Type type, uint8_t id): UIElement(type, id) {};

    template <typename... Args>
    DerivedElement* withChildren(UIElement* childElement, Args... moreChildElements);
    DerivedElement* withChildren() { return static_cast<DerivedElement*>(this); };

  private:
    UIElementBase() = delete;
    void addChild(UIElement* childElement);

};
template <typename DerivedElement>
inline UIElementBase<DerivedElement>::~UIElementBase() {}; 


template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withTitle(const char* title, bool pmem) {
  _title = title;
  _isTitlePmem = pmem;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withTitle(const FlashStr* title) {
  _title = reinterpret_cast<const char*>(title);
  _isTitlePmem = true;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withInstruction(const char* instruction, bool pmem) {
  _instruction = instruction;
  _isInstructionPmem = pmem;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withInstruction(const FlashStr* instruction) {
  _instruction = reinterpret_cast<const char*>(instruction);
  _isInstructionPmem = true;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withFooter(const char* footer, bool pmem) {
  _footer = footer;
  _isFooterPmem = pmem;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::withFooter(const FlashStr* footer) {
  _footer = reinterpret_cast<const char*>(footer);
  _isFooterPmem = true;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::setHidden(bool hidden) {
  _isHidden = hidden;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
DerivedElement* UIElementBase<DerivedElement>::isRefreshable(bool refreshable) {
  _isRefreshable = refreshable;
  return static_cast<DerivedElement*>(this);
};

template <typename DerivedElement>
template <typename... Args>
DerivedElement* UIElementBase<DerivedElement>::withSubNodes(UIElement* subNode, Args... moreSubNodes) {
  subNode->_isHidden = true; // subNodes do not show up in selectors/subMenus
  addChild(subNode);
  return withSubNodes(moreSubNodes...);
};

template <typename DerivedElement>
template <typename... Args>
DerivedElement* UIElementBase<DerivedElement>::withChildren(UIElement* childElement, Args... moreChildElements) {
  addChild(childElement);
  return withChildren(moreChildElements...);
};

template <typename DerivedElement>
void UIElementBase<DerivedElement>::addChild(UIElement* childElement) {
  UIElement** newChildren = new UIElement*[_numChildren+1];
  for (uint8_t i = 0; i < _numChildren; i++) {
    newChildren[i] = _children[i];
  }
  newChildren[_numChildren] = childElement;
  childElement->setParent(this);
  if (_children) delete[] _children;
  _children = newChildren;
  _numChildren++;
};

#endif