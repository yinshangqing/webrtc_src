/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <fstream>
#include <string>

int main(int argc, char* argv[]) {
  std::string output_file;

  // Parse arguments to find the output file path
  for (int i = 1; i < argc; ++i) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
    std::string arg = argv[i];
#pragma clang diagnostic pop
    if (arg.find("--isolated-script-test-output=") == 0) {
      output_file = arg.substr(30);
    }
  }

  // Write the valid dummy JSON results if requested
  if (!output_file.empty()) {
    std::ofstream f(output_file);
    f << "{\n"
         "  \"version\": 3,\n"
         "  \"interrupted\": false,\n"
         "  \"path_delimiter\": \".\",\n"
         "  \"num_failures_by_type\": {\n"
         "    \"FAIL\": 0,\n"
         "    \"PASS\": 1,\n"
         "    \"SKIP\": 0\n"
         "  },\n"
         "  \"tests\": {\n"
         "    \"EmptyTest\": {\n"
         "      \"Empty\": {\n"
         "        \"expected\": \"PASS\",\n"
         "        \"actual\": \"PASS\"\n"
         "      }\n"
         "    }\n"
         "  }\n"
         "}\n";
  }

  return 0;
}
