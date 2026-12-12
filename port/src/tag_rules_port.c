/* Test switch and trace of the Mod Settings battle rules (src/battle/tag_rules*.c, tag_cpu_revive.c). */
#include <stdio.h>
#include <stdlib.h>

/* BT3_TAG_TEST_RULES=<mode>: src/battle/tag_rules_test.c (0 = off). */
int Port_TagRulesTest(void) {
    static int mode = -1;
    if (mode < 0) {
        const char *v = getenv("BT3_TAG_TEST_RULES");
        mode = v ? atoi(v) : 0;
    }
    return mode;
}
/* kind 1 taunt (actor, pad, action), 2 CPU revive start (helper, body, dash frames), 3 CPU revive end (helper,
   body, cooldown), 9.. fixture values. Printed with BT3_TAG_TRACE or the fixture. */
void Port_TagRulesTrace(int kind, int a, int b, int c) {
    static int on = -1;
    if (on < 0) on = getenv("BT3_TAG_TRACE") != NULL || Port_TagRulesTest() != 0;
    if (on) fprintf(stderr, "tagrules kind=%d a=%d b=%d c=%d\n", kind, a, b, c);
}
