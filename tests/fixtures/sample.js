// JavaScript sample
import { readFile } from "node:fs/promises";

const LIMIT = 42;

async function load(path) {
  const text = await readFile(path, "utf8");
  const lines = text.split("\n").filter(Boolean);
  return { path, count: lines.length, ok: true, missing: null };
}

const template = `limit=${LIMIT}`;
load("data.txt").then((r) => console.log(r, template, undefined, NaN));
