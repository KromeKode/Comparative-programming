import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

final lib = DynamicLibrary.open(
  Platform.isMacOS ? 'libagenda.dylib' : 'libagenda.so',
);

final class Agenda extends Opaque {}

typedef AgendaTask = Void Function(Pointer<Agenda>, Uint64, Pointer<Void>);

final agendaNew = lib
    .lookupFunction<Pointer<Agenda> Function(), Pointer<Agenda> Function()>(
      'agenda_new',
    );
final agendaFree = lib
    .lookupFunction<
      Void Function(Pointer<Agenda>),
      void Function(Pointer<Agenda>)
    >('agenda_free');
final agendaAt = lib
    .lookupFunction<
      Int Function(
        Pointer<Agenda>,
        Uint64,
        Pointer<NativeFunction<AgendaTask>>,
        Pointer<Void>,
      ),
      int Function(
        Pointer<Agenda>,
        int,
        Pointer<NativeFunction<AgendaTask>>,
        Pointer<Void>,
      )
    >('agenda_at');
final agendaRun = lib
    .lookupFunction<
      Uint64 Function(Pointer<Agenda>),
      int Function(Pointer<Agenda>)
    >('agenda_run');

const agendaOk = 0;

class Job {
  final String name;
  final int start, every, times;
  int done = 0;
  Job(this.name, this.start, this.every, this.times);
}

final jobs = <Job>[];
final output = StringBuffer();

// The task, for every job. fromFunction needs a top-level or static function, which
// can't capture anything, so the job travels as the context: not a real pointer, but
// the job's place in jobs, as an address, which C passes back without looking at it.
void tick(Pointer<Agenda> agenda, int now, Pointer<Void> context) {
  final job = jobs[context.address];
  job.done++;
  output.writeln('$now ${job.name} ${job.done}/${job.times}');
  if (job.done < job.times &&
      agendaAt(agenda, now + job.every, tickPointer, context) != agendaOk) {
    // An exception can't go back through C, so this ends the program.
    stderr.writeln('ticker: out of memory');
    exit(1);
  }
}

// A C function pointer that calls tick. It lasts as long as the program, so the agenda
// can keep it.
final tickPointer = Pointer.fromFunction<AgendaTask>(tick);

// "NAME START EVERY TIMES", with one space between each.
final line = RegExp(r'^([^ ]+) ([0-9]{1,9}) ([0-9]{1,9}) ([0-9]{1,4})$');

Future<void> main() async {
  var status = 0;
  final lines = (await utf8.decodeStream(stdin)).split('\n');
  if (lines.last == '') lines.removeLast();
  for (var i = 0; i < lines.length; i++) {
    var text = lines[i];
    if (text.endsWith('\r')) text = text.substring(0, text.length - 1);
    if (text.isEmpty) continue;
    final match = line.firstMatch(text);
    if (match == null || int.parse(match[4]!) == 0) {
      stderr.writeln('ticker: line ${i + 1}: expected NAME START EVERY TIMES');
      status = 1;
      continue;
    }
    jobs.add(
      Job(
        match[1]!,
        int.parse(match[2]!),
        int.parse(match[3]!),
        int.parse(match[4]!),
      ),
    );
  }
  final agenda = agendaNew();
  if (agenda == nullptr) throw OutOfMemoryError();
  final int ran;
  try {
    for (var i = 0; i < jobs.length; i++) {
      if (agendaAt(
            agenda,
            jobs[i].start,
            tickPointer,
            Pointer.fromAddress(i),
          ) !=
          agendaOk) {
        throw OutOfMemoryError();
      }
    }
    ran = agendaRun(agenda);
  } finally {
    agendaFree(agenda);
  }
  output.writeln('ran $ran tasks');
  stdout.write(output);
  exitCode = status;
}
