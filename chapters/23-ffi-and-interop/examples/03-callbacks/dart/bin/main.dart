// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libtemplate.dylib' : 'libtemplate.so',
);

final class TemplateOutput extends Opaque {}

final class TemplateError extends Struct {
  @Int()
  external int code;
  @Uint32()
  external int line;
  @Uint32()
  external int column;
}

const templateLookupFailed = 3;

// The callback's C type.
typedef TemplateLookup =
    Int Function(Pointer<Void>, Pointer<Uint8>, Size, Pointer<TemplateOutput>);

final templateWrite = lib
    .lookupFunction<
      Void Function(Pointer<TemplateOutput>, Pointer<Uint8>, Size),
      void Function(Pointer<TemplateOutput>, Pointer<Uint8>, int)
    >('template_write');
final templateRender = lib
    .lookupFunction<
      Pointer<Uint8> Function(
        Pointer<Uint8>,
        Size,
        Pointer<NativeFunction<TemplateLookup>>,
        Pointer<Void>,
        Pointer<Size>,
        Pointer<TemplateError>,
      ),
      Pointer<Uint8> Function(
        Pointer<Uint8>,
        int,
        Pointer<NativeFunction<TemplateLookup>>,
        Pointer<Void>,
        Pointer<Size>,
        Pointer<TemplateError>,
      )
    >('template_render');
final templateFree = lib
    .lookupFunction<
      Void Function(Pointer<Uint8>),
      void Function(Pointer<Uint8>)
    >('template_free');
final templateError = lib
    .lookupFunction<Pointer<Utf8> Function(Int), Pointer<Utf8> Function(int)>(
      'template_error',
    );

class RenderError implements Exception {
  final int line, column;
  final String message;
  RenderError(this.line, this.column, this.message);
}

// Copies bytes into C's memory, from the arena.
Pointer<Uint8> toNative(Arena arena, List<int> bytes) {
  final p = arena<Uint8>(bytes.isEmpty ? 1 : bytes.length);
  p.asTypedList(bytes.length).setAll(0, bytes);
  return p;
}

Uint8List render(Uint8List text, Map<String, Uint8List> values) {
  var missing = '';
  return using((arena) {
    // A closure: it reads values, and sets missing, so it needs no context pointer.
    // NativeCallable.isolateLocal makes a C function pointer that calls it, on this
    // thread, while C runs; exceptionalReturn is what C gets if it throws.
    final callback = NativeCallable<TemplateLookup>.isolateLocal((
      Pointer<Void> context,
      Pointer<Uint8> name,
      int length,
      Pointer<TemplateOutput> out,
    ) {
      final key = latin1.decode(name.asTypedList(length));
      final value = values[key];
      if (value == null) {
        missing = key;
        return 1;
      }
      templateWrite(out, toNative(arena, value), value.length);
      return 0;
    }, exceptionalReturn: 1);
    final length = arena<Size>();
    final error = arena<TemplateError>();
    final result = templateRender(
      toNative(arena, text),
      text.length,
      callback.nativeFunction,
      nullptr,
      length,
      error,
    );
    // Unlike a pointer from fromFunction, a NativeCallable must be closed, after which
    // C mustn't call it.
    callback.close();
    if (result == nullptr) {
      final message = error.ref.code == templateLookupFailed
          ? 'no value for "$missing"'
          : templateError(error.ref.code).toDartString();
      throw RenderError(error.ref.line, error.ref.column, message);
    }
    // asTypedList sees C's memory; fromList copies it into Dart's, before it's freed.
    final rendered = Uint8List.fromList(result.asTypedList(length.value));
    templateFree(result);
    return rendered;
  });
}

Future<void> main() async {
  final input = BytesBuilder(copy: false);
  await stdin.forEach(input.add);
  final bytes = input.takeBytes();
  // The names as latin1 strings, one character to each byte, so that any bytes can be
  // a key.
  final values = <String, Uint8List>{};
  var at = 0,
      lines = 0,
      status = 0; // lines: the number of lines before the template
  while (at < bytes.length) {
    var end = bytes.indexOf(0x0a, at);
    if (end == -1) end = bytes.length;
    var line = Uint8List.sublistView(bytes, at, end);
    at = end + 1 < bytes.length ? end + 1 : bytes.length;
    lines++;
    if (line.isNotEmpty && line.last == 0x0d) {
      line = Uint8List.sublistView(line, 0, line.length - 1);
    }
    if (line.isEmpty) break;
    final equals = line.indexOf(0x3d);
    if (equals == -1) {
      stderr.writeln('render: line $lines: expected name=value');
      status = 1;
      continue;
    }
    values[latin1.decode(Uint8List.sublistView(line, 0, equals))] =
        Uint8List.sublistView(line, equals + 1); // later values win
  }
  if (status == 0) {
    try {
      stdout.add(render(Uint8List.sublistView(bytes, at), values));
    } on RenderError catch (error) {
      stderr.writeln(
        'render: line ${lines + error.line}, column ${error.column}: '
        '${error.message}',
      );
      status = 1;
    }
  }
  exitCode = status;
}
