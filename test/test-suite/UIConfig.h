#ifndef _test_UIConfig_h
#define _test_UIConfig_h


#define UP_BUTTON_PIN    6
#define DOWN_BUTTON_PIN  4
#define LEFT_BUTTON_PIN  3
#define RIGHT_BUTTON_PIN 7
#define MENU_BUTTON_PIN  2
#define ENTER_BUTTON_PIN 5

#include <SixButtonUI.h>
#include <SixButtonUITestHelper.h>
#include <sixbuttonui/Strings.h>

using namespace SixButtonUIStrings;
using namespace sixbuttonui;

enum TestElement : uint8_t {
  MAIN_MENU = 1,
  RAM_SELECTOR,
  PMEM_SELECTOR,
  TEXTBOX,
  DEFAULT_COMBO_BOX,
  PRELOADED_COMBO_BOX,
  SECOND,
  THIRD,
  EMPTY_WIZARD,
  FULL_WIZARD,
  LIMITED_TEXTBOX,
  MESSAGE_SELECTOR,
  RAM_MESSAGE_SELECTOR,
  PLAIN_ENTER_SELECTOR,
  WHOLE_NAME_COMBO_BOX,
  REFRESHABLE_SELECTOR,
  REFRESH_AT_ENTER_SELECTOR
};

ViewModel MODEL(UIElement::Type::UNDEFINED);
SixButtonUI* sixButtonUI = nullptr;

void render(ViewModel viewModel) {
  // No-ops without SIXBUTTONUI_ENABLE_MCP, which this suite leaves off.
  SixButtonUI::mcpSetCursor(0, 0);
  SixButtonUI::mcpPrint('x');
  MODEL = static_cast<ViewModel&&>(viewModel);  // Move data into global struct
}

void loadSelectorModel(SelectorModel* model, void* /*state*/) {
  model->setNumOptions(2);
  model->setCurrValue("shoe");
  model->setOption(0, F("one"), F("buckle"));
  model->setOption(1, F("two"), F("shoe"));
}

void loadSelectorModelRAM(SelectorModel* model, void* /*state*/) {
  model->setNumOptions(2);
  model->setCurrValue("shoe");
  model->setOption(0, "one", "buckle");
  model->setOption(1, "two", "shoe");
}

// What the render function last drew when an onEnter function ran. The
// title has room for the test titles, which are all shorter.
UIElement::Type typeAtEnter = UIElement::Type::UNDEFINED;
char titleAtEnter[20] = "";
void* captureScreenAtEnter(const char* /*name*/, bool /*namePmem*/, const char* /*value*/,
                           bool /*valuePmem*/, void* state) {
  typeAtEnter = MODEL.getType();
  titleAtEnter[0] = '\0';
  if (MODEL.getTitleLine() && MODEL.isTitlePmem()) {
    strncpy_P(titleAtEnter, MODEL.getTitleLine(), sizeof(titleAtEnter) - 1);
  } else if (MODEL.getTitleLine()) {
    strncpy(titleAtEnter, MODEL.getTitleLine(), sizeof(titleAtEnter) - 1);
  }
  titleAtEnter[sizeof(titleAtEnter) - 1] = '\0';
  return state;
}

void* showMessageAtEnter(const char* name, bool namePmem, const char* value,
                         bool valuePmem, void* state) {
  sixButtonUI->showMessage(F("Saving..."));
  return captureScreenAtEnter(name, namePmem, value, valuePmem, state);
}

void* showRamMessageAtEnter(const char* name, bool namePmem, const char* value,
                            bool valuePmem, void* state) {
  sixButtonUI->showMessage("Wait");
  return captureScreenAtEnter(name, namePmem, value, valuePmem, state);
}

// State that changes outside the UI, which the refreshable selector shows
const char* liveOptionName = "old";
void loadLiveSelectorModel(SelectorModel* model, void* /*state*/) {
  model->setNumOptions(1);
  model->setOption(0, liveOptionName, "live");
}

// Changes the live state and asks for a refresh while staying put, as an
// onEnter function whose save changes what the screen shows might
void* refreshAtEnter(const char* /*name*/, bool /*namePmem*/, const char* /*value*/,
                     bool /*valuePmem*/, void* state) {
  liveOptionName = "new";
  sixButtonUI->refresh();
  sixButtonUI->unsetNext();
  return state;
}

void* showPopupAtEnter(const char* /*name*/, bool /*namePmem*/, const char* /*value*/,
                       bool /*valuePmem*/, void* state) {
  sixButtonUI->showPopup(PopupWidget::Type::USER_CANCELABLE, F("Hello"));
  return state;
}

void initializeTextBox(TextInputModel* model, void* /*state*/) {
  model->setInitialValue(F("bar"));
}

void loadBasicComboBoxModel(SelectorModel* model, void* /*state*/) {
  const char* searchPrefix = model->getSearchPrefix();
  if (!searchPrefix || searchPrefix[0] == '\0') {
    model->setNumOptions(2);
    model->setOptionRaw(0, PSTR("a"), true, PSTR("a"), true);
    model->setOptionRaw(1, "b", false, nullptr, false);
  } else if (strcmp(searchPrefix, "b") == 0) {
    model->setNumOptions(2);
    model->setOptionRaw(0, "e", false, PSTR("be"), true);
    model->setOptionRaw(1, PSTR("r"), true, nullptr, false);
  } else {
    model->setNumOptions(0);
  }
}

// Completes whole names while few match, as a search of saved names does
void loadWholeNameComboBoxModel(SelectorModel* model, void* /*state*/) {
  const char* searchPrefix = model->getSearchPrefix();
  if (!searchPrefix || searchPrefix[0] == '\0') {
    model->setNumOptions(3);
    model->setOptionRaw(0, "Big Muff", false, "1", false);
    model->setOptionRaw(1, "Boss DD-7", false, "2", false);
    model->setOptionRaw(2, "Cry Baby", false, "3", false);
  } else if (strcmp(searchPrefix, "B") == 0) {
    model->setNumOptions(2);
    model->setOptionRaw(0, "ig Muff", false, "1", false);
    model->setOptionRaw(1, "oss DD-7", false, "2", false);
  } else if (strcmp(searchPrefix, "Bo") == 0) {
    model->setNumOptions(1);
    model->setOptionRaw(0, "ss DD-7", false, "2", false);
  } else {
    model->setNumOptions(0);
  }
}

void loadPreloadedComboBoxModel(SelectorModel* model, void* state) {
  if (!model->getSearchPrefix()) { // not initialized
    model->setCurrValue("be");
    model->setNumOptions(1);
    model->setOption(0, F("be"), F("be"));
  } else {
    loadBasicComboBoxModel(model, state);
  }
}

char* capturedSelectionName = nullptr;
char* capturedSelectionValue = nullptr;
void* captureSelectorValue(const char* selectionName, bool namePmem, const char* selectionValue, bool valuePmem, void* state) {
  capturedSelectionName = namePmem ? strdup_P (selectionName) : strdup(selectionName);
  capturedSelectionValue = valuePmem ? strdup_P(selectionValue) : strdup(selectionValue);
  return state;
}

char* capturedText = nullptr;
void* captureTextValue(const char* value, void* state) {
  capturedText = strdup(value);
  return state;
}

char** capturedWizardValues = nullptr;
uint8_t capturedWizardNumSelections = 0;
void* captureWizardValues(const char** selectionValues, uint8_t numSelections, void* state) {
  if (capturedWizardValues) {
    for (uint8_t i = 0; i < capturedWizardNumSelections; i++) {
      if (capturedWizardValues[i]) free(capturedWizardValues[i]);
    }
    delete[] capturedWizardValues;
    capturedWizardValues = nullptr;
  }
  capturedWizardNumSelections = numSelections;
  capturedWizardValues = new char*[numSelections]();
  for (uint8_t i = 0; i < numSelections; i++) {
    capturedWizardValues[i] = selectionValues[i] ? strdup(selectionValues[i]) : nullptr;
  }
  return state;
}

void loadWizardModel(WizardModel* /*model*/, void* /*state*/) {
  // No initial values for the step selectors,
  // any step that is never viewed will have value nullptr
}

void loadWizardModelFull(WizardModel* model, void* /*state*/) {
  model->setStepInitialValue(0, F("shoe"));
  model->setStepInitialValue(1, "shoe");
  model->setStepInitialValue(2, F("buckle"));
}

NavigationConfig* navConfig = nullptr;

SixButtonUI* initSixButtonUI() {
  navConfig = new NavigationConfig(
    subMenu(TestElement::MAIN_MENU)
      ->withTitle(F("Main Menu"))
      ->withInstruction(F("Press"))
      ->withFooter(F("Back"))
      ->withMenuItems(
        subMenu()
          ->withTitle(F("First"))
          ->withMenuItems(
            selector(TestElement::RAM_SELECTOR)
              ->withTitle("RAM-selector") // non-PROGMEM for test
              ->withInstruction("Press")
              ->withFooter("Enter")
              ->withModelFunction(loadSelectorModel)
              ->onEnter(captureSelectorValue),
            selector(TestElement::PMEM_SELECTOR)
              ->withTitle(F("PMEM-selector")) // PROGMEM for test
              ->withInstruction(F("Drink"))
              ->withFooter(F("Back"))
              ->withModelFunction(loadSelectorModel)
              ->onEnter(captureSelectorValue),
            textInput(TestElement::TEXTBOX)
              ->withTitle(F("TextBox"))
              ->withInitialValue(F("foo")) // model function overrides this
              ->withModelFunction(initializeTextBox)
              ->onEnter(captureTextValue),
            comboBox(TestElement::DEFAULT_COMBO_BOX)
              ->withTitle(F("DefaultComboBox"))
              ->withModelFunction(loadBasicComboBoxModel)
              ->onEnter(captureSelectorValue),
            comboBox(TestElement::PRELOADED_COMBO_BOX)
              ->withTitle(F("PreloadedComboBox"))
              ->withModelFunction(loadPreloadedComboBoxModel)
              ->onEnter(captureSelectorValue),
            textInput(TestElement::LIMITED_TEXTBOX)
              ->withTitle(F("LimitedTextBox"))
              ->withInitialValue(F("abcdef")) // longer than its limit
              ->withMaxLength(4)
              ->onEnter(captureTextValue),
            selector(TestElement::MESSAGE_SELECTOR)
              ->withTitle(F("Message"))
              ->withModelFunction(loadSelectorModel)
              ->onEnter(showMessageAtEnter),
            selector(TestElement::RAM_MESSAGE_SELECTOR)
              ->withTitle(F("RamMessage"))
              ->withModelFunction(loadSelectorModel)
              ->onEnter(showRamMessageAtEnter),
            selector(TestElement::PLAIN_ENTER_SELECTOR)
              ->withTitle(F("PlainEnter"))
              ->withModelFunction(loadSelectorModel)
              ->onEnter(captureScreenAtEnter),
            comboBox(TestElement::WHOLE_NAME_COMBO_BOX)
              ->withTitle(F("WholeNames"))
              ->withModelFunction(loadWholeNameComboBoxModel)
              ->onEnter(captureSelectorValue),
            selector(TestElement::REFRESHABLE_SELECTOR)
              ->withTitle(F("Live"))
              ->withModelFunction(loadLiveSelectorModel)
              ->setRefreshable(true)
              ->onEnter(showPopupAtEnter),
            selector(TestElement::REFRESH_AT_ENTER_SELECTOR)
              ->withTitle(F("LiveAtEnter"))
              ->withModelFunction(loadLiveSelectorModel)
              ->setRefreshable(true)
              ->onEnter(refreshAtEnter)
          ),
        selector(TestElement::SECOND)
          ->withTitle(F("Second"))
          ->withInstruction(F("Check"))
          ->withFooter(F("Enter"))
          ->withModelFunction(loadSelectorModel)
          ->onEnter(captureSelectorValue),
        selector(TestElement::THIRD)
          ->withTitle(F("Third"))
          ->withInstruction(F("Check"))
          ->withFooter(F("Enter"))
          ->withModelFunction(loadSelectorModelRAM)
          ->onEnter(captureSelectorValue),
        wizard(TestElement::EMPTY_WIZARD)
          ->withTitle(F("EmptyWizard"))
          ->withInstruction(F("Setup"))
          ->withFooter(F("Enter"))
          ->withModelFunction(loadWizardModel)
          ->withSteps(
            selector()
              ->withTitle(F("1st Step"))
              ->withModelFunction(loadSelectorModel),
            selector()
              ->withTitle(F("Middle Step"))
              ->withModelFunction(loadSelectorModel),
            selector()
              ->withTitle(F("Last Step"))
              ->withModelFunction(loadSelectorModel)
          )
          ->onEnter(captureWizardValues),
        wizard(TestElement::FULL_WIZARD)
          ->withTitle(F("FullWizard"))
          ->withInstruction(F("Setup"))
          ->withFooter(F("Enter"))
          ->withModelFunction(loadWizardModelFull)
          ->withSteps(
            selector()
              ->withTitle(F("1st Step"))
              ->withModelFunction(loadSelectorModel),
            selector()
              ->withTitle(F("Middle Step"))
              ->withModelFunction(loadSelectorModel),
            selector()
              ->withTitle(F("Last Step"))
              ->withModelFunction(loadSelectorModel)
          )
          ->onEnter(captureWizardValues)
        ),
    subMenu()
      ->withTitle(F("Settings"))
      ->withMenuItems(
        subMenu()
          ->withTitle(F("Clock")),
        subMenu()
          ->withTitle(F("Date"))
      )
  );

  sixButtonUI = new SixButtonUI(
        UP_BUTTON_PIN,    DOWN_BUTTON_PIN,
        LEFT_BUTTON_PIN,  RIGHT_BUTTON_PIN,
        MENU_BUTTON_PIN,  ENTER_BUTTON_PIN,
        render,
        navConfig
  );
  return sixButtonUI;
}

SixButtonUITestHelper helper(initSixButtonUI());


#endif
