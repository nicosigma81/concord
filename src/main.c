#include "application.h"
#include "base.h"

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

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  print_args(argc, argv);

  struct config conf = {
      .horizontal_resolution = 1920,
      .vertical_resolution = 1080,
      .font_size = 16,
      .font_path = "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf",
  };

  struct application app;
  application_init(&app, &conf);
  application_run(&app);
  application_free(&app);

  exit(EXIT_SUCCESS);
}
