// RadioFoundry: Codec2's assert() (README.RadioFoundry). The C library's would abort(), and newlib's abort() takes heap
// from _sbrk, which here is the main stack's floor: a failed check is counted and named (m17Voice.c) and the frame
// goes on instead
#ifndef RFOUNDRY_CODEC2_ASSERT_H
#define RFOUNDRY_CODEC2_ASSERT_H
void m17_c2_assert(const char *file, int line);
#endif
#undef assert
#define assert(e) ((e) ? (void)0 : m17_c2_assert(__FILE_NAME__, __LINE__))
