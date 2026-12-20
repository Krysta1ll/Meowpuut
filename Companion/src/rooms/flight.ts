// 「回家」, the New Year flight, as a still picture of this minute. The backend says where the flight is and what lies over the
// sky (src-tauri/src/voyage.rs); the sky is drawn here with the same shader the phones use.

import { invoke } from "@tauri-apps/api/core";
import { hasEngine } from "../glyph";

const UNIFORMS = 27;
const NIGHT = "#0E0F1A";

interface Sky {
  gl: WebGL2RenderingContext;
  voyage: WebGLUniformLocation | null;
  rows: WebGLUniformLocation | null;
}

let sky: Promise<Sky> | null = null;

async function open(): Promise<Sky> {
  const gl = document.createElement("canvas").getContext("webgl2", { preserveDrawingBuffer: true, antialias: false });
  if (!gl) throw new Error("no WebGL 2");
  const program = gl.createProgram();
  const add = (type: number, source: string): void => {
    const shader = gl.createShader(type)!;
    gl.shaderSource(shader, source);
    gl.compileShader(shader);
    gl.attachShader(program, shader);
  };
  add(gl.VERTEX_SHADER, "#version 300 es\nvoid main() { gl_Position = vec4(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1., 0., 1.); }");
  add(gl.FRAGMENT_SHADER, await invoke<string>("flight_shader"));
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(program) ?? "the sky's shader");
  gl.useProgram(program);
  return { gl, voyage: gl.getUniformLocation(program, "voyage"), rows: gl.getUniformLocation(program, "rows") };
}

async function draw(w: number, h: number, cats: boolean): Promise<HTMLCanvasElement> {
  const [{ gl, voyage, rows }, reply] = await Promise.all([(sky ??= open()), invoke<ArrayBuffer>("flight_picture", { ask: { w, h, cats } })]);
  gl.canvas.width = w;
  gl.canvas.height = h;
  gl.viewport(0, 0, w, h);
  gl.uniform4fv(voyage, new Float32Array(reply, 0, UNIFORMS * 4));
  gl.uniform1f(rows, h);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  const size = (): [HTMLCanvasElement, CanvasRenderingContext2D] => {
    const cv = document.createElement("canvas");
    cv.width = w;
    cv.height = h;
    return [cv, cv.getContext("2d")!];
  };
  const [over, paper] = size();
  paper.putImageData(new ImageData(new Uint8ClampedArray(reply, UNIFORMS * 16), w, h), 0, 0);
  const [made, g] = size();
  g.drawImage(gl.canvas, 0, 0);
  g.drawImage(over, 0, 0);
  return made;
}

const drawn = new Map<string, { minute: number; picture: Promise<HTMLCanvasElement> }>();

/** One pixel of the flight to `scale` points. `painted` runs once it is there. Without the engine (a browser) it stays night. */
export function flight(w: number, h: number, o: { cats?: boolean; scale?: number; painted?: () => void } = {}): HTMLCanvasElement {
  const cv = document.createElement("canvas");
  const k = o.scale ?? 1;
  [w, h] = [Math.round(w / k), Math.round(h / k)];
  cv.width = w;
  cv.height = h;
  cv.style.cssText = `display:block;width:${w * k}px;height:${h * k}px;image-rendering:pixelated`;
  const g = cv.getContext("2d")!;
  g.fillStyle = NIGHT;
  g.fillRect(0, 0, w, h);
  if (!hasEngine) return cv;
  const key = `${w} ${h} ${!!o.cats}`;
  const minute = Math.floor(Date.now() / 60_000);
  let one = drawn.get(key);
  if (one?.minute !== minute) {
    one = { minute, picture: draw(w, h, !!o.cats) };
    drawn.set(key, one);
  }
  void one.picture.then((picture) => {
    g.drawImage(picture, 0, 0);
    o.painted?.();
  });
  return cv;
}
