#!/usr/bin/env node
// Radial 命令行客户端：把一条命令发到运行中的窗口，回读 JSON 结果
const net = require("node:net");
const fs = require("node:fs");
const path = require("node:path");
const { spawn } = require("node:child_process");

function fail(message) {
    process.stdout.write(JSON.stringify({ ok: false, error: String(message) }) + "\n");
    process.exitCode = 1;
}

async function main() {
    const args = process.argv.slice(2);
    if (args[0] === "start") {
        const exe = [path.join(__dirname,"Radial.exe"), path.join(__dirname,"release","Radial.exe"),
                     path.join(__dirname,"build","ninja","Radial.exe")].find(p => fs.existsSync(p));
        if (!exe) throw new Error("Radial.exe not found");
        const child = spawn(exe, [], { detached: true, stdio: "ignore" });
        await new Promise((resolve, reject) => {
            child.once("spawn", resolve);
            child.once("error", reject);
        });
        child.unref();
        process.stdout.write(JSON.stringify({ ok: true, pid: child.pid }) + "\n");
        return;
    }

    let command;
    if (args[0] === "--file") command = JSON.parse(fs.readFileSync(args[1], "utf8").replace(/^\uFEFF/, ""));
    else if (args.length) command = { ...JSON.parse(args[1] || "{}"), op: args[0] };
    else command = JSON.parse(fs.readFileSync(0, "utf8").replace(/^\uFEFF/, ""));

    const endpoint = "\\\\.\\pipe\\" + (process.env.SCISKETCH_PIPE || "Trace.Editor");
    const socket = net.createConnection(endpoint);
    const response = await new Promise((resolve, reject) => {
        let data = "";
        socket.setEncoding("utf8");
        socket.setTimeout(30000, () => socket.destroy(new Error("editor timed out")));
        socket.on("error", reject);
        socket.once("connect", () => socket.write(JSON.stringify(command) + "\n"));
        socket.on("data", (chunk) => {
            data += chunk;
            const end = data.indexOf("\n");
            if (end >= 0) {
                socket.destroy();
                resolve(data.slice(0, end));
            }
        });
        socket.on("close", () => reject(new Error("editor disconnected")));
    });
    const result = JSON.parse(response);
    process.stdout.write(response + "\n");
    process.exitCode = result.ok ? 0 : 1;
}

main().catch((error) => fail(error.message));
