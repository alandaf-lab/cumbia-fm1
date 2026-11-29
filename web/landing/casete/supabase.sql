-- pocketcumbia · el casete de la comunidad. Pégalo completo en Supabase → SQL Editor → Run (una sola vez).

-- quién puede borrar: tu correo de administrador
create table public.admins (email text primary key);
insert into public.admins values ('TU_CORREO_PERSONAL');   -- cambia esto por tu correo antes de darle Run
alter table public.admins enable row level security;

create or replace function public.es_admin() returns boolean
language sql stable security definer set search_path = public as $$
  select exists (select 1 from admins where email = coalesce(auth.jwt() ->> 'email', ''))
$$;

-- huella de quien sube (la IP pasada por un hash: no se guarda la IP)
create or replace function public.huella() returns text
language sql stable as $$
  select encode(extensions.digest(coalesce(split_part(
    current_setting('request.headers', true)::json ->> 'x-forwarded-for', ',', 1), 'sin-ip') || 'pocketcumbia', 'sha256'), 'hex')
$$;

-- las canciones
create table public.canciones (
  id uuid primary key default gen_random_uuid(),
  creada timestamptz not null default now(),
  titulo text not null check (char_length(titulo) between 1 and 80),
  artista text not null check (char_length(artista) between 1 and 60),
  ciudad text check (char_length(ciudad) <= 60),
  ig text check (char_length(ig) <= 40),
  estante text not null check (estante in ('cumbias', 'rebajadas')),
  daw boolean not null default false,
  duracion real not null,
  audio text not null check (audio ~ '^(subidas/[a-z0-9-]+\.mp3|https://alandaf-lab\.github\.io/cumbia-fm1/casete/audio/[a-z0-9-]+\.mp3)$'),
  declaro boolean not null check (declaro),
  permiso boolean not null check (permiso),
  vol int, pista int,
  reportes int not null default 0,
  oculta boolean not null default false,
  huella text,
  check ((estante = 'cumbias' and duracion between 45 and 270) or (estante = 'rebajadas' and duracion between 45 and 390))
);

-- cada estante va llenando sus casetes de 12 en 12
create table public.contadores (estante text primary key, n int not null default 0);
insert into public.contadores values ('cumbias', 0), ('rebajadas', 0);
alter table public.contadores enable row level security;

create or replace function public.al_subir() returns trigger
language plpgsql security definer set search_path = public as $$
declare h text := huella(); k int; c int;
begin
  if coalesce(current_setting('request.jwt.claims', true)::json ->> 'role', '') = 'anon' then
    select count(*) into k from canciones where huella = h and creada > now() - interval '1 day';
    if k >= 2 then raise exception 'Solo se pueden subir 2 canciones al día. Vuelve mañana.'; end if;
  end if;
  update contadores set n = n + 1 where estante = new.estante returning n into c;
  new.vol := (c - 1) / 12 + 1;
  new.pista := (c - 1) % 12 + 1;
  new.huella := h; new.creada := now(); new.reportes := 0; new.oculta := false;
  return new;
end $$;
create trigger al_subir before insert on public.canciones for each row execute function public.al_subir();

alter table public.canciones enable row level security;
create policy "se ven las que no están ocultas" on public.canciones for select to anon, authenticated using (not oculta or es_admin());
create policy "cualquiera sube" on public.canciones for insert to anon, authenticated with check (true);
create policy "el admin cambia" on public.canciones for update to authenticated using (es_admin());
create policy "el admin borra" on public.canciones for delete to authenticated using (es_admin());

grant select (id, creada, titulo, artista, ciudad, ig, estante, daw, duracion, audio, vol, pista) on public.canciones to anon;
grant insert (titulo, artista, ciudad, ig, estante, daw, duracion, audio, declaro, permiso) on public.canciones to anon, authenticated;
grant select, update, delete on public.canciones to authenticated;

-- reportar: 3 personas distintas y se oculta sola hasta que la revises
create table public.reportes (cancion uuid references public.canciones on delete cascade, huella text, primary key (cancion, huella));
alter table public.reportes enable row level security;

create or replace function public.reportar(cancion_id uuid) returns void
language plpgsql security definer set search_path = public as $$
begin
  insert into reportes values (cancion_id, huella()) on conflict do nothing;
  if found then
    update canciones set reportes = reportes + 1, oculta = oculta or reportes + 1 >= 3 where id = cancion_id;
  end if;
end $$;
grant execute on function public.reportar(uuid) to anon, authenticated;

-- el audio: MP3 de hasta 15 MB, se oye público, se sube a subidas/, solo el admin borra
insert into storage.buckets (id, name, public, file_size_limit, allowed_mime_types)
values ('canciones', 'canciones', true, 15728640, array['audio/mpeg']);
create policy "cualquiera sube audio" on storage.objects for insert to anon, authenticated
  with check (bucket_id = 'canciones' and name like 'subidas/%');
create policy "el admin borra audio" on storage.objects for delete to authenticated
  using (bucket_id = 'canciones' and public.es_admin());

-- las pruebas que ya estaban, para que no arranque vacío (bórralas cuando quieras desde el panel)
insert into public.canciones (titulo, artista, ciudad, estante, daw, duracion, audio, declaro, permiso) values
  ('Prueba uno', 'Alan Daf', 'Monterrey', 'cumbias', false, 80, 'https://alandaf-lab.github.io/cumbia-fm1/casete/audio/a.mp3', true, true),
  ('Prueba dos, rebajada', 'Alan Daf', 'Monterrey', 'rebajadas', false, 90, 'https://alandaf-lab.github.io/cumbia-fm1/casete/audio/b.mp3', true, true),
  ('Prueba tres, boom bap', 'Alan Daf', 'Monterrey', 'cumbias', true, 80, 'https://alandaf-lab.github.io/cumbia-fm1/casete/audio/c.mp3', true, true);
