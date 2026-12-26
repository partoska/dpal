Daemon Pal (dpal)

Installed files:
  bin\dpal.exe             The dpal command-line tool.
  lib\libdpal.a            The library for MinGW-w64, with its pkg-config
                           file.
  include\dpal.h           The library headers.

Quick start:
  dpal -C --detach         Start the control process.
  dpal -l -a               List all managed processes.
  dpal -k                  Shut down the control process.

Run "dpal -h" for full usage. The control process and its commands
share a working directory (default: %DPAL_HOME% or
%USERPROFILE%\.dpal); pass the same -D to both when using a custom
location.

Daemon Pal is licensed under the MIT License.
