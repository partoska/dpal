Daemon Pal (dpal)

Installed files:
  /usr/local/bin/dpal      The dpal command-line tool.
  /usr/local/lib/libdpal.a The library, with its pkg-config file.
  /usr/local/include/dpal.h The library headers.

Quick start:
  dpal -C --detach         Start the control process.
  dpal -l -a               List all managed processes.
  dpal -k                  Shut down the control process.

Run "dpal -h" for full usage. The control process and its command
executors share a working directory (default: ${DPAL_HOME} or
${HOME}/.dpal); pass the same -D to both when using a custom location.

Daemon Pal is licensed under the MIT License.
