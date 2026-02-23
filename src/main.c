#include "application.h"
#include "base.h"
#include "logging.h"

void print_args(const int argc, const char *argv[]) {
  string_t args[argc];
  for (int i = 0; i < argc; i++) {
    string_from_cstr(&args[i], argv[i]);
  }

  for (int i = 0; i < argc; i++) {
    printf("%s, ", args[i].bytes);
    string_free(&args[i]);
  }
  printf("\n");
}

static int conf_font_no = 0;
static inline void config_add_font(struct config *conf, int size, char *path) {
  conf->font_sizes[conf_font_no] = size;
  conf->font_paths[conf_font_no] = path;
  conf->font_sizes[conf_font_no + 1] = 0;
  conf->font_paths[conf_font_no + 1] = NULL;
  conf_font_no++;
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  print_args(argc, argv);

  struct config conf = {
      .horizontal_resolution = 1920,
      .vertical_resolution = 1080,
      .local_echo = 0,
  };
  config_add_font(&conf, 20, "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf");
  config_add_font(&conf, 20, "/usr/share/fonts/TTF/Roboto-Regular.ttf");

  struct application app;
  application_init(&app, &conf);
  application_run_main(&app);
  application_free(&app);

  exit(EXIT_SUCCESS);
}
