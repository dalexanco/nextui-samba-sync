#ifndef __UI_HELP_HPP__
#define __UI_HELP_HPP__

/*
 * The controls help of a page (design system §11): its title and its keys. The music player
 * finds them in a table by help id; this pak has three pages, thus each page gives its own.
 */

/** One row of a help: the button, and what it does on the page. */
struct ControlHelp {
    const char* button;
    const char* action;
};

/** The help of a page. `controls` ends with a row of nulls. */
struct PageHelp {
    const char* title;
    const ControlHelp* controls;
};

#endif
