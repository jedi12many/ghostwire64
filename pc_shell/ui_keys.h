/* The key presses the screens understand, whatever the platform sends. */
#ifndef UI_KEYS_H
#define UI_KEYS_H

enum UiKey {
    UI_UP, UI_DOWN, UI_LEFT, UI_RIGHT, UI_OK, UI_BACK,
    UI_CHAR,                 /* typing: the character comes with it         */
    UI_ERASE,
    UI_PREV_TAB,             /* the shoulder buttons, or Shift+Tab and Tab  */
    UI_NEXT_TAB,
    UI_DEBUG_WIN,            /* these three work only with app->debug       */
    UI_DEBUG_CASH,
    UI_DEBUG_CRED
};

#endif
