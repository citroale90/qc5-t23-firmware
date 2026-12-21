# Recording tests

Run the following commands in this directory. Use a disposable working
directory for any compiled fixture. Never use a real recording archive.

* Run `python3 ui-test.py` with Node.js and Chrome. Set `CHROME` to the
  browser executable outside the default macOS installation. The page uses
  synthetic responses and clips. It tests both languages, narrow screens,
  settings, remote browsing, pagination, cancellation and deletion.
* On Linux, with libsmb2 development files installed, use the commands
  below to run the loopback FTP fixture. It binds to 127.0.0.1 on port 21561
  and uses a temporary working directory. The test binary uses assertions.
  The Samba fixture requires a separate isolated SMB3 test server with
  synthetic data. It is not started by this command.

```sh
cc -Os -UNDEBUG -ffunction-sections -fdata-sections \
  -I../../native/common -I../../native/media/native-integrated/native-features \
  test-record.c -Wl,--gc-sections $(pkg-config --cflags --libs libsmb2) -o test-record
python3 ftp.py
```
