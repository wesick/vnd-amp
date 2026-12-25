import WebKit
let a = CommandLine.arguments
let app = NSApplication.shared; app.setActivationPolicy(.prohibited)
var tries = 0
func poll(_ w: WKWebView) { w.evaluateJavaScript("window.err ? 'ERR '+window.err : (window.result||'')") { r, e in
  let s = r as? String ?? ""
  if s.hasPrefix("ERR") { print(s); exit(1) }
  if s.isEmpty { tries += 1; if tries > 200 { print("no result", e as Any); exit(1) }; DispatchQueue.main.asyncAfter(deadline: .now()+0.1) { poll(w) }; return }
  let items = try! JSONSerialization.jsonObject(with: s.data(using: .utf8)!) as! [String: String]
  for (k, v) in items { try! Data(base64Encoded: String(v[v.index(after: v.firstIndex(of: ",")!)...]))!.write(to: URL(fileURLWithPath: a[2] + "/" + k)) }
  print(items.keys.sorted()); exit(0) } }
let w = WKWebView(frame: NSRect(x:0,y:0,width:400,height:300))
let u = URL(string: a[1])!; w.loadFileURL(u, allowingReadAccessTo: u.deletingLastPathComponent()); poll(w); app.run()
