// Puts what the program prints, and how it ends, into the page, where run.py reads it.
var Module = (() => {
  const result = document.createElement("pre");
  result.id = "result";
  document.body.append(result);
  const add = (line) => { result.append(line.replace(/\x1b\[\d*m/g, "") + "\n"); };
  return { print: add, printErr: add, onExit: (code) => add(`exit code ${code}`), onAbort: (why) => add(`aborted: ${why}`) };
})();
