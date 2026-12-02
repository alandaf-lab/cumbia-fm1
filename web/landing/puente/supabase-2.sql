-- pocketcumbia · El puente del papa, parte 2: contacto, origen y conteo de instalaciones.
-- Pégalo completo en Supabase → SQL Editor → Run (una sola vez).

-- el correo (opcional, solo lo ve el admin) y si la canción se grabó en la página o se subió como archivo
alter table public.canciones add column correo text check (char_length(correo) <= 120);
alter table public.canciones add column origen text check (origen in ('grabada', 'archivo'));
grant insert (correo, origen) on public.canciones to anon, authenticated;

-- instalaciones del firmware: solo la fecha y la versión, nada de quien instala
create table public.instalaciones (
  id bigint generated always as identity primary key,
  creada timestamptz not null default now(),
  version text check (char_length(version) <= 20)
);
alter table public.instalaciones enable row level security;
create policy "el admin ve las instalaciones" on public.instalaciones for select to authenticated using (es_admin());
grant select on public.instalaciones to authenticated;

create or replace function public.instalado(v text) returns void
language sql security definer set search_path = public as $$
  insert into instalaciones (version) values (left(v, 20))
$$;
grant execute on function public.instalado(text) to anon, authenticated;
