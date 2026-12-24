/* 单线程主机测试只替代临界区宏。 */
#define taskENTER_CRITICAL() ((void)0)
#define taskEXIT_CRITICAL() ((void)0)
