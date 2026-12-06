#include "McpTests.h"

void setup() {
  Serial.begin(9600);
  while (!Serial);

  // The AVR suite also tests "poll() reads and dispatches codes received on UART0"; Serial's receive buffer can't be fed in a simulator.
  TestFunction tests[] = {
    testParser_validCodes,
    testParser_ignoresGarbagePrefix,
    testParser_ignoresUnknownCode,
    testParser_discardsOverlongLine,
    testParser_splitAcrossFeedCalls,
    testEscape_plainTextUnchanged,
    testEscape_escapesSpecialChars,
    testEscape_pmemSource,
    testEscape_nullSourceProducesEmptyString,
    testEscape_truncatesCleanlyWhenTooLong,
    testDisplayText_plainCharUnchanged,
    testDisplayText_escapesSpecialChars,
    testDisplayText_hexEncodesNonPrintable,
    testDispatch_upDownMoveSelection,
    testDispatch_leftRightAreNoOpsOnSelector,
    testDispatch_enterCapturesSelectionAndNavigatesBack,
    testDispatch_longPressCodesAlsoFireOnPressed,
    testDispatch_enLongVariantBehavesLikeEnToday,
    testDispatch_menuBackTogglesRootMenu
  };

  runTestSuiteShowMem(tests, nullptr, after);
}

void loop() {}
