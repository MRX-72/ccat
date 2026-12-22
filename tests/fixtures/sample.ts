// TypeScript sample
interface User {
  id: number;
  name: string;
  admin?: boolean;
}

type Pair<T> = [T, T];

function greet(user: User): string {
  const flag: boolean = user.admin ?? false;
  return `Hello ${user.name}${flag ? "!" : ""}`;
}

const users: User[] = [{ id: 1, name: "ada", admin: true }];
console.log(users.map(greet), 123 as number, null);
