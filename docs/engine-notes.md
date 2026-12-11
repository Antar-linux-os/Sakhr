# Notes for whoever drives the engine next

Two rules that cost us a crash each, written down so the next app does not
rediscover them as a random segfault.

## Never reload from inside an engine signal

`Fm::FileOperation::finished` and the folder's own change signals arrive while
libfm-qt is still delivering the file infos of the job it just finished. Calling
`Fm::Folder::reload()` there (our `refresh()`) starts a second listing on top of
the one in flight, and `Fm::Folder::onFileInfoFinished()` then reads through a
null: a SEGV at `0x20`, from a queued event, minutes later and in another call
stack, which is why it looks random.

The rule: defer it one turn, and keep one in flight.

```cpp
connect(operation, &Fm::FileOperation::finished, this, [this]() {
    if (reloadPending_)
        return;
    reloadPending_ = true;
    QTimer::singleShot(0, this, [this]() {
        reloadPending_ = false;
        refresh();
    });
});
```

`src/apps/filemanager/filemanagerwindow.cpp` does exactly this in `watch()`. If a
third surface touches folders, it copies the pattern rather than calling
`reload()` from a slot.

## A timer that outlives its frame must own what it touches

`QTimer::singleShot(ms, [&local]() { ... })` is a use-after-scope waiting for a
slow machine: the timer is not cancelled when the function returns. Capture a
`std::shared_ptr` (or give the timer a context object so Qt cancels it), never a
reference into the frame.

## How these were found

An AddressSanitizer build of the file manager, run in a loop:

```sh
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DSAKHR_FILEMANAGER=ON \
  -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer -g" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address"
cmake --build build-asan
ASAN_OPTIONS=detect_leaks=0 ./build-asan/src/apps/filemanager/sakhr-filemanager \
  --selftest /tmp/sakhr-asan
```

One crash in fifteen release runs; the sanitizer run handed over the stack on
the sixth try. The `soak` job in `.github/workflows/filemanager.yml` runs the
same loop on every push, fifty runs plain and twenty under the sanitizer.
